/*
 * 【学習用サンプルコード】
 *
 * Windows CCD APIの呼び出し方と、表示パス・モニター情報の
 * 構造体の使い方を理解するためのコードである。
 * 実行や動作保証を目的としたものではなく、Windows環境での
 * ビルド・実行確認も行っていない。
 *
 * このAPIで分かるのはWindowsが管理している表示構成までであり、
 * モニター内部で現在どの入力が選ばれているかは分からない。
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#pragma comment(lib, "User32.lib")

int main(void)
{
    UINT32 path_count = 0;
    UINT32 mode_count = 0;
    LONG result = GetDisplayConfigBufferSizes(
        QDC_ONLY_ACTIVE_PATHS, &path_count, &mode_count);

    if (result != ERROR_SUCCESS) {
        fprintf(stderr, "GetDisplayConfigBufferSizes failed: %ld\n", result);
        return 1;
    }

    DISPLAYCONFIG_PATH_INFO *paths =
        (DISPLAYCONFIG_PATH_INFO *)calloc(path_count, sizeof(*paths));
    DISPLAYCONFIG_MODE_INFO *modes =
        (DISPLAYCONFIG_MODE_INFO *)calloc(mode_count, sizeof(*modes));

    if (paths == NULL || modes == NULL) {
        fprintf(stderr, "allocation failed\n");
        free(paths);
        free(modes);
        return 1;
    }

    result = QueryDisplayConfig(
        QDC_ONLY_ACTIVE_PATHS,
        &path_count,
        paths,
        &mode_count,
        modes,
        NULL);

    if (result != ERROR_SUCCESS) {
        fprintf(stderr, "QueryDisplayConfig failed: %ld\n", result);
        free(paths);
        free(modes);
        return 1;
    }

    for (UINT32 i = 0; i < path_count; i++) {
        DISPLAYCONFIG_TARGET_DEVICE_NAME target_name;
        ZeroMemory(&target_name, sizeof(target_name));
        target_name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
        target_name.header.size = sizeof(target_name);
        target_name.header.adapterId = paths[i].targetInfo.adapterId;
        target_name.header.id = paths[i].targetInfo.id;

        result = DisplayConfigGetDeviceInfo(&target_name.header);

        printf("path %u: ", i);
        if (result == ERROR_SUCCESS &&
            target_name.monitorFriendlyDeviceName[0] != L'\0') {
            printf("%ls", target_name.monitorFriendlyDeviceName);
        } else {
            printf("(unknown monitor)");
        }

        UINT32 mode_index = paths[i].sourceInfo.modeInfoIdx;
        if (mode_index != DISPLAYCONFIG_PATH_MODE_IDX_INVALID &&
            mode_index < mode_count &&
            modes[mode_index].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
            printf(" %ux%u",
                   modes[mode_index].sourceMode.width,
                   modes[mode_index].sourceMode.height);
        }

        printf("\n");
    }

    free(paths);
    free(modes);
    return 0;
}
