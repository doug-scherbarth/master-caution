// test/test_callout_cfg/hal_mock.c
#include "hal.h"
#include <string.h>

hal_sd_status_t mock_sd_status = HAL_SD_NOT_FOUND;
const char     *mock_sd_text   = "";

hal_sd_status_t hal_sd_read_file(const char *path, char *buf, size_t max_len, size_t *out_len) {
    if (strcmp(path, "/CALLOUTS.CFG") != 0) return HAL_SD_NOT_FOUND;
    if (mock_sd_status != HAL_SD_OK) return mock_sd_status;
    size_t n = strlen(mock_sd_text);
    if (n >= max_len) return HAL_SD_TOO_BIG;
    memcpy(buf, mock_sd_text, n + 1);
    if (out_len) *out_len = n;
    return HAL_SD_OK;
}
