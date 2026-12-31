/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */
#include <string.h>

#include "esp_partition.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "nvs_handle.hpp"
#include "unity.h"

/* C++ API coverage for a custom default NVS partition label
 * (CONFIG_NVS_DEFAULT_PART_NAME). The test only runs when the partition table provides
 * both the "nvs" and the "nvs_custom" NVS partitions, see
 * sdkconfig.ci.custom_default_partition and partitions_custom_nvs.csv. */

#define NVS_CUSTOM_DEFAULT_PART_NAME "nvs_custom"
#define NVS_LEGACY_DEFAULT_PART_NAME "nvs"
#define NVS_CUSTOM_DEFAULT_NS        "custom_default_ns"

static bool s_custom_default_partition_available(void)
{
    if (strcmp(NVS_DEFAULT_PART_NAME, NVS_CUSTOM_DEFAULT_PART_NAME) != 0) {
        return false;
    }

    const esp_partition_t *custom = esp_partition_find_first(
            ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, NVS_CUSTOM_DEFAULT_PART_NAME);
    const esp_partition_t *legacy = esp_partition_find_first(
            ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, NVS_LEGACY_DEFAULT_PART_NAME);

    return custom != NULL && legacy != NULL;
}

TEST_CASE("nvs::open_nvs_handle() uses the configured default partition", "[nvs_custom_default]")
{
    if (!s_custom_default_partition_available()) {
        TEST_IGNORE_MESSAGE("build is not configured with a custom default NVS partition");
    }

    /* the return codes of the deinit calls are ignored on purpose */
    nvs_flash_deinit_partition(NVS_LEGACY_DEFAULT_PART_NAME);
    nvs_flash_deinit_partition(NVS_CUSTOM_DEFAULT_PART_NAME);
    TEST_ESP_OK(nvs_flash_erase_partition(NVS_LEGACY_DEFAULT_PART_NAME));
    TEST_ESP_OK(nvs_flash_erase_partition(NVS_CUSTOM_DEFAULT_PART_NAME));

    TEST_ESP_OK(nvs_flash_init());

    esp_err_t err = ESP_FAIL;
    std::unique_ptr<nvs::NVSHandle> handle = nvs::open_nvs_handle(NVS_CUSTOM_DEFAULT_NS, NVS_READWRITE, &err);
    TEST_ESP_OK(err);
    TEST_ASSERT_NOT_NULL(handle.get());
    TEST_ESP_OK(handle->set_item("val", static_cast<int32_t>(200)));
    TEST_ESP_OK(handle->commit());
    handle.reset();

    /* the entry must be readable through the C API on the configured label */
    nvs_handle_t c_handle;
    int32_t value = 0;
    TEST_ESP_OK(nvs_open_from_partition(NVS_CUSTOM_DEFAULT_PART_NAME, NVS_CUSTOM_DEFAULT_NS, NVS_READONLY, &c_handle));
    TEST_ESP_OK(nvs_get_i32(c_handle, "val", &value));
    TEST_ASSERT_EQUAL_INT32(200, value);
    nvs_close(c_handle);

    /* and must not be visible in the legacy "nvs" partition */
    TEST_ESP_OK(nvs_flash_init_partition(NVS_LEGACY_DEFAULT_PART_NAME));
    TEST_ESP_OK(nvs_open_from_partition(NVS_LEGACY_DEFAULT_PART_NAME, NVS_CUSTOM_DEFAULT_NS, NVS_READWRITE, &c_handle));
    value = 0;
    TEST_ESP_ERR(ESP_ERR_NVS_NOT_FOUND, nvs_get_i32(c_handle, "val", &value));
    nvs_close(c_handle);

    TEST_ESP_OK(nvs_flash_deinit_partition(NVS_LEGACY_DEFAULT_PART_NAME));
    TEST_ESP_OK(nvs_flash_deinit());
}
