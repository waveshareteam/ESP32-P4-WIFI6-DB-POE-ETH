/* SPDX-License-Identifier: Apache-2.0 */

#include <stdatomic.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_private/gpio.h"
#include "soc/io_mux_reg.h"
#include "board_ethernet.h"
#include "esp_board_manager_includes.h"
#include "esp_check.h"
#include "esp_eth.h"
#include "esp_eth_netif_glue.h"
#include "esp_event.h"

static const char *TAG = "board_ethernet";
static esp_eth_handle_t ethernet_handle;
static esp_netif_t *ethernet_netif;
static esp_eth_netif_glue_handle_t ethernet_glue;
static bool ethernet_started;
static esp_event_handler_instance_t boot_link_handler;
static atomic_bool boot_readable;
static atomic_bool ethernet_link_up;
#define BOOT_TXD1_GPIO GPIO_NUM_35

bool board_ethernet_link_up(void)
{
    return atomic_load(&ethernet_link_up);
}

bool board_boot_button_read(bool *pressed)
{
    if (!pressed || !atomic_load(&boot_readable)) {
        return false;
    }
    *pressed = gpio_get_level(BOOT_TXD1_GPIO) == 0;
    return atomic_load(&boot_readable);
}

// Key1 has an external pull-up (R40). Change the mux only at link transitions,
// never by polling the TX data line or testing whether DHCP has finished.
static void boot_link_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (!data || *(esp_eth_handle_t *)data != arg) {
        return;
    }
    // Keep the status bar independent of the Ethernet app's visibility and IP lease.
    if (id == ETHERNET_EVENT_CONNECTED) {
        atomic_store(&ethernet_link_up, true);
    } else if (id == ETHERNET_EVENT_DISCONNECTED || id == ETHERNET_EVENT_STOP || id == ETHERNET_EVENT_START) {
        atomic_store(&ethernet_link_up, false);
    }
    atomic_store(&boot_readable, false);
    if (id == ETHERNET_EVENT_START || id == ETHERNET_EVENT_DISCONNECTED) {
        if (gpio_set_direction(BOOT_TXD1_GPIO, GPIO_MODE_INPUT) == ESP_OK &&
            gpio_func_sel(BOOT_TXD1_GPIO, FUNC_GPIO35_GPIO35) == ESP_OK) {
            atomic_store(&boot_readable, true);
        }
    } else if (id == ETHERNET_EVENT_CONNECTED) {
        // Restore the same output function used by the IDF RMII driver before netif starts DHCP.
        ESP_ERROR_CHECK_WITHOUT_ABORT(gpio_iomux_output(BOOT_TXD1_GPIO, FUNC_GPIO35_EMAC_PHY_TXD1_PAD));
    }
}

static void remove_boot_link_handler(void)
{
    if (boot_link_handler) {
        esp_event_handler_instance_unregister(ETH_EVENT, ESP_EVENT_ANY_ID, boot_link_handler);
        boot_link_handler = NULL;
    }
    atomic_store(&boot_readable, false);
    atomic_store(&ethernet_link_up, false);
}

esp_err_t board_ethernet_init(void)
{
    if (ethernet_handle) {
        return ESP_OK;
    }
    esp_err_t ret = esp_netif_init();
    ESP_RETURN_ON_FALSE(ret == ESP_OK || ret == ESP_ERR_INVALID_STATE, ret, TAG, "Initialize netif failed");
    ret = esp_event_loop_create_default();
    ESP_RETURN_ON_FALSE(ret == ESP_OK || ret == ESP_ERR_INVALID_STATE, ret, TAG, "Create event loop failed");
    ESP_RETURN_ON_ERROR(esp_board_manager_init_device_by_name(ESP_BOARD_DEVICE_NAME_ETHERNET), TAG,
                        "Initialize Ethernet device failed");

    dev_ethernet_handles_t *handles = NULL;
    ret = esp_board_manager_get_device_handle(ESP_BOARD_DEVICE_NAME_ETHERNET, (void **)&handles);
    if (ret != ESP_OK || !handles || !handles->eth_handle) {
        ret = ret != ESP_OK ? ret : ESP_ERR_INVALID_STATE;
        goto fail_device;
    }
    esp_netif_config_t netif_config = ESP_NETIF_DEFAULT_ETH();
    ethernet_netif = esp_netif_new(&netif_config);
    if (!ethernet_netif) {
        ret = ESP_ERR_NO_MEM;
        goto fail_device;
    }
    // Register before netif glue so it always sees TXD1 restored on link-up.
    ret = esp_event_handler_instance_register(ETH_EVENT, ESP_EVENT_ANY_ID, boot_link_event,
                                              handles->eth_handle, &boot_link_handler);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "BOOT and Ethernet link indicator unavailable: %s", esp_err_to_name(ret));
    }
    ethernet_glue = esp_eth_new_netif_glue(handles->eth_handle);
    if (!ethernet_glue) {
        ret = ESP_ERR_NO_MEM;
        goto fail_netif;
    }
    ret = esp_netif_attach(ethernet_netif, ethernet_glue);
    if (ret == ESP_OK) {
        ret = esp_eth_start(handles->eth_handle);
    }
    if (ret == ESP_OK) {
        ethernet_handle = handles->eth_handle;
        ethernet_started = true;
        return ESP_OK;
    }
    esp_eth_del_netif_glue(ethernet_glue);
    ethernet_glue = NULL;
fail_netif:
    remove_boot_link_handler();
    esp_netif_destroy(ethernet_netif);
    ethernet_netif = NULL;
fail_device:
    if (esp_board_manager_deinit_device_by_name(ESP_BOARD_DEVICE_NAME_ETHERNET) != ESP_OK) {
        ESP_LOGE(TAG, "Clean up Ethernet device failed");
    }
    return ret;
}

esp_err_t board_ethernet_deinit(void)
{
    if (!ethernet_handle) {
        return ESP_OK;
    }
    if (ethernet_started) {
        ESP_RETURN_ON_ERROR(esp_eth_stop(ethernet_handle), TAG, "Stop Ethernet failed");
        ethernet_started = false;
    }
    remove_boot_link_handler();
    if (ethernet_glue) {
        ESP_RETURN_ON_ERROR(esp_eth_del_netif_glue(ethernet_glue), TAG, "Delete Ethernet glue failed");
        ethernet_glue = NULL;
    }
    if (ethernet_netif) {
        esp_netif_destroy(ethernet_netif);
        ethernet_netif = NULL;
    }
    ESP_RETURN_ON_ERROR(esp_board_manager_deinit_device_by_name(ESP_BOARD_DEVICE_NAME_ETHERNET), TAG,
                        "Deinitialize Ethernet device failed");
    ethernet_handle = NULL;
    return ESP_OK;
}

esp_err_t board_ethernet_get_info(board_ethernet_info_t *info)
{
    ESP_RETURN_ON_FALSE(info, ESP_ERR_INVALID_ARG, TAG, "Invalid Ethernet info");
    memset(info, 0, sizeof(*info));
    ESP_RETURN_ON_FALSE(ethernet_handle && ethernet_netif, ESP_ERR_INVALID_STATE, TAG, "Ethernet is not initialized");
    eth_speed_t speed = ETH_SPEED_10M;
    eth_duplex_t duplex = ETH_DUPLEX_HALF;
    ESP_RETURN_ON_ERROR(esp_netif_get_ip_info(ethernet_netif, &info->ip), TAG, "Get IP failed");
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(ethernet_handle, ETH_CMD_G_MAC_ADDR, info->mac), TAG, "Get MAC failed");
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(ethernet_handle, ETH_CMD_G_PHY_ADDR, &info->phy_addr), TAG, "Get PHY address failed");
    if (esp_netif_is_netif_up(ethernet_netif)) {
        ESP_RETURN_ON_ERROR(esp_eth_ioctl(ethernet_handle, ETH_CMD_G_SPEED, &speed), TAG, "Get speed failed");
        ESP_RETURN_ON_ERROR(esp_eth_ioctl(ethernet_handle, ETH_CMD_G_DUPLEX_MODE, &duplex), TAG, "Get duplex failed");
        info->link_up = true;
    }
    info->speed_mbps = speed == ETH_SPEED_100M ? 100 : 10;
    info->full_duplex = duplex == ETH_DUPLEX_FULL;
    return ESP_OK;
}
