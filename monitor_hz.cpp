#include <windows.h>
#include <conio.h>  // _kbhit() для прерывания паузы по нажатию клавиши
#include <cstdio>  // Легковесная библиотека для вывода текста (printf, fprintf)
#include <cstring> // Легковесная библиотека для сравнения и копирования строк (strcmp, strncpy)
#include <cstdlib> // Библиотека для конвертации (atoi, atof) и работы с памятью (malloc, free)
#include <climits>
#include <cerrno>

void print_help() {
    printf("Usage: monitor_hz.exe [options]\n");
    printf("Options:\n");
    printf("  -m <index> [index2]  Monitor index(es) (Default: 0)\n");
    printf("  -f <hz1> [hz2]       Refresh rate(s) in Hz\n");
    printf("  -r <WxH> [WxH2]      Resolution(s), e.g. 1920x1080\n");
    printf("  -d <seconds>         Delay between switches in seconds (Default: 2.0)\n");
    printf("  -p [seconds]         Pause before exit; any key press skips the wait. No pause if -p is omitted (-p alone = 6.0)\n\n");
}

void list_monitors() {
    printf("Available Monitors in the system:\n");
    printf("--------------------------------------------------\n");

    DISPLAY_DEVICE list_dd;
    int index = 0;
    while (true) {
        SecureZeroMemory(&list_dd, sizeof(list_dd));
        list_dd.cb = sizeof(list_dd);
        char monitor_friendly_name[250] = "";

        if (!EnumDisplayDevices(NULL, index, &list_dd, 0)) break;

        if (list_dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) {
            DEVMODE list_dm;
            SecureZeroMemory(&list_dm, sizeof(list_dm));
            list_dm.dmSize = sizeof(list_dm);

            if (EnumDisplaySettings(list_dd.DeviceName, ENUM_CURRENT_SETTINGS, &list_dm)) {
                printf("Monitor Index: %d\n", index);
                printf("  System Name:  %s\n", list_dd.DeviceName);
                printf("  GPU Model:    %s\n", list_dd.DeviceString);

                bool found_friendly_name = false;
                UINT32 numPathIdentifiers = 0, numModeIdentifiers = 0;
                if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &numPathIdentifiers, &numModeIdentifiers) == ERROR_SUCCESS) {
                    DISPLAYCONFIG_PATH_INFO* pathArray = (DISPLAYCONFIG_PATH_INFO*)malloc(sizeof(DISPLAYCONFIG_PATH_INFO) * numPathIdentifiers);
                    DISPLAYCONFIG_MODE_INFO* modeArray = (DISPLAYCONFIG_MODE_INFO*)malloc(sizeof(DISPLAYCONFIG_MODE_INFO) * numModeIdentifiers);

                    if (pathArray && modeArray && QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &numPathIdentifiers, pathArray, &numModeIdentifiers, modeArray, NULL) == ERROR_SUCCESS) {
                        for (UINT32 p = 0; p < numPathIdentifiers; ++p) {
                            DISPLAYCONFIG_SOURCE_DEVICE_NAME sourceName;
                            SecureZeroMemory(&sourceName, sizeof(sourceName));
                            sourceName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
                            sourceName.header.size = sizeof(sourceName);
                            sourceName.header.adapterId = pathArray[p].sourceInfo.adapterId;
                            sourceName.header.id = pathArray[p].sourceInfo.id;

                            if (DisplayConfigGetDeviceInfo(&sourceName.header) == ERROR_SUCCESS) {
                                char currentGdiName[32];
                                WideCharToMultiByte(CP_ACP, 0, sourceName.viewGdiDeviceName, -1, currentGdiName, sizeof(currentGdiName), NULL, NULL);
                                if (strcmp(currentGdiName, list_dd.DeviceName) == 0) {
                                    DISPLAYCONFIG_TARGET_DEVICE_NAME targetName;
                                    SecureZeroMemory(&targetName, sizeof(targetName));
                                    targetName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
                                    targetName.header.size = sizeof(targetName);
                                    targetName.header.adapterId = pathArray[p].targetInfo.adapterId;
                                    targetName.header.id = pathArray[p].targetInfo.id;
                                    if (DisplayConfigGetDeviceInfo(&targetName.header) == ERROR_SUCCESS && targetName.monitorFriendlyDeviceName[0] != L'\0') {
                                        WideCharToMultiByte(CP_ACP, 0, targetName.monitorFriendlyDeviceName, -1, monitor_friendly_name, sizeof(monitor_friendly_name), NULL, NULL);
                                        found_friendly_name = true;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    free(pathArray);
                    free(modeArray);
                }

                if (!found_friendly_name) {
                    DISPLAY_DEVICE monitor_dd;
                    SecureZeroMemory(&monitor_dd, sizeof(monitor_dd));
                    monitor_dd.cb = sizeof(monitor_dd);
                    if (EnumDisplayDevices(list_dd.DeviceName, 0, &monitor_dd, 0)) {
                        strncpy(monitor_friendly_name, monitor_dd.DeviceString, sizeof(monitor_friendly_name) - 1);
                    } else {
                        strncpy(monitor_friendly_name, "Generic PnP Monitor", sizeof(monitor_friendly_name) - 1);
                    }
                }

                printf("  Monitor Name: %s\n", monitor_friendly_name);
                printf("  Current Mode: %ldx%ld @ %ld Hz\n", list_dm.dmPelsWidth, list_dm.dmPelsHeight, list_dm.dmDisplayFrequency);
                printf("--------------------------------------------------\n");
            }
        }
        index++;
    }
}

bool parse_resolution(const char* value, int& width, int& height) {
    char* end = NULL;
    errno = 0;
    long parsed_width = strtol(value, &end, 10);
    if (errno == ERANGE || end == value || (*end != 'x' && *end != 'X')) return false;

    const char* height_start = end + 1;
    errno = 0;
    long parsed_height = strtol(height_start, &end, 10);
    if (errno == ERANGE || end == height_start || *end != '\0' || parsed_width <= 0 || parsed_height <= 0 ||
        parsed_width > INT_MAX || parsed_height > INT_MAX) return false;

    width = static_cast<int>(parsed_width);
    height = static_cast<int>(parsed_height);
    return width > 0 && height > 0;
}

bool switch_monitor(int idx, int target_hz, int target_width, int target_height) {
    DISPLAY_DEVICE dd;
    SecureZeroMemory(&dd, sizeof(dd));
    dd.cb = sizeof(dd);

    if (!EnumDisplayDevices(NULL, idx, &dd, 0)) {
        fprintf(stderr, "Error: Could not find monitor with index %d.\n", idx);
        return false;
    }
    printf("Found target monitor: %s\n", dd.DeviceName);

    DEVMODE dm;
    SecureZeroMemory(&dm, sizeof(dm));
    dm.dmSize = sizeof(dm);
    if (!EnumDisplaySettings(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm)) {
        fprintf(stderr, "Error: Could not retrieve display settings for monitor %d.\n", idx);
        return false;
    }

    DWORD fields = 0;
    if (target_hz > 0) {
        dm.dmDisplayFrequency = target_hz;
        fields |= DM_DISPLAYFREQUENCY;
    }
    if (target_width > 0 && target_height > 0) {
        dm.dmPelsWidth = target_width;
        dm.dmPelsHeight = target_height;
        fields |= DM_PELSWIDTH | DM_PELSHEIGHT;
    }
    dm.dmFields = fields;

    printf("Applying mode on monitor %d", idx);
    if (target_width > 0 && target_height > 0) printf(": %dx%d", target_width, target_height);
    if (target_hz > 0) printf(" @ %d Hz", target_hz);
    printf("...\n");

    LONG result = ChangeDisplaySettingsEx(dd.DeviceName, &dm, NULL, 0, NULL);
    if (result == DISP_CHANGE_SUCCESSFUL) {
        printf("Successfully changed monitor %d.\n", idx);
        return true;
    }
    fprintf(stderr, "Failed to change monitor %d. Error code: %ld\n", idx, result);
    return false;
}

int pause_and_exit(int code, double pause_seconds = 0.0) {
    if (pause_seconds <= 0.0) return code;

    printf("Press any key to exit now, or wait %.2f seconds...\n", pause_seconds);
    DWORD deadline = GetTickCount() + static_cast<DWORD>(pause_seconds * 1000.0);
    while (GetTickCount() < deadline) {
        if (_kbhit()) {
            getchar(); // Проглотить буфер клавиатуры, чтобы прерывание было мгновенным
            break;
        }
        Sleep(50);
    }
    return code;
}

int main(int argc, char* argv[]) {
    const char* NAME = "Monitor Refresh Change";
    const char* VERSION = "0.3.0";
    const char* AUTHOR = "(C) antony3d | https://github.com/antony3d/monitor-hz";
    int monitor_index = 0, monitor_index2 = -1;
    int freq1 = 0, freq2 = 0;
    int width1 = 0, height1 = 0, width2 = 0, height2 = 0;
    double delay_seconds = 2.0;
    double pause_seconds = 0.0; // Без -p паузы нет
    bool f_specified = false, f2_specified = false, m2_specified = false;
    bool r_specified = false, r2_specified = false;

    printf("%s v%s\n", NAME, VERSION);
    printf("%s\n", AUTHOR);

    if (argc == 1) {
        print_help();
        list_monitors();
        return pause_and_exit(0, pause_seconds);
    }

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_help();
            return pause_and_exit(0, pause_seconds);
        } else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            monitor_index = atoi(argv[++i]);
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                monitor_index2 = atoi(argv[++i]);
                m2_specified = true;
            }
        } else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            freq1 = atoi(argv[++i]);
            f_specified = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                freq2 = atoi(argv[++i]);
                f2_specified = true;
            }
        } else if (strcmp(argv[i], "-r") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: Missing resolution after -r.\n");
                return pause_and_exit(1, pause_seconds);
            }
            if (!parse_resolution(argv[++i], width1, height1)) {
                fprintf(stderr, "Error: Invalid resolution. Use -r <width>x<height>, e.g. -r 1920x1080.\n");
                return pause_and_exit(1, pause_seconds);
            }
            r_specified = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                if (!parse_resolution(argv[++i], width2, height2)) {
                    fprintf(stderr, "Error: Invalid second resolution. Use -r <width>x<height> [width2xheight2].\n");
                    return pause_and_exit(1, pause_seconds);
                }
                r2_specified = true;
            }
        } else if (strcmp(argv[i], "-d") == 0 && i + 1 < argc) {
            delay_seconds = atof(argv[++i]);
        } else if (strcmp(argv[i], "-p") == 0) {
            if (i + 1 < argc && argv[i + 1][0] != '-') pause_seconds = atof(argv[++i]);
            else pause_seconds = 6.0; // -p без значения — дефолтная пауза 6 секунд
        }
    }

    if (!f_specified && !r_specified) {
        printf("\nSpecify at least one of -f <hz> or -r <WxH>.\n\n");
        print_help();
        return pause_and_exit(1, pause_seconds);
    }

    bool multi_monitor = m2_specified;
    int stages = (f2_specified || r2_specified) ? 2 : 1;
    printf("Running with parameters:\n");
    if (multi_monitor) {
        printf(" -> Monitor 1 Index: %d\n", monitor_index);
        printf(" -> Monitor 2 Index: %d\n", monitor_index2);
    } else {
        printf(" -> Monitor Index: %d\n", monitor_index);
        if (stages == 2) printf(" -> Delay: %.2f seconds\n", delay_seconds);
    }
    if (f_specified) printf(" -> Frequencies: %d%s\n", freq1, f2_specified ? " (two-stage/two-monitor mode)" : " Hz");
    if (r_specified) printf(" -> Resolution 1: %dx%d%s\n", width1, height1, r2_specified ? " (second value supplied)" : "");
    if (r2_specified) printf(" -> Resolution 2: %dx%d\n", width2, height2);
    printf("\n");

    if (multi_monitor) {
        int second_hz = f2_specified ? freq2 : freq1;
        int second_width = r2_specified ? width2 : width1;
        int second_height = r2_specified ? height2 : height1;
        if (!switch_monitor(monitor_index, f_specified ? freq1 : 0, r_specified ? width1 : 0, r_specified ? height1 : 0)) return pause_and_exit(1, pause_seconds);
        if (!switch_monitor(monitor_index2, f_specified ? second_hz : 0, r_specified ? second_width : 0, r_specified ? second_height : 0)) return pause_and_exit(1, pause_seconds);
        return pause_and_exit(0, pause_seconds);
    }

    if (!switch_monitor(monitor_index, f_specified ? freq1 : 0, r_specified ? width1 : 0, r_specified ? height1 : 0)) return pause_and_exit(1, pause_seconds);
    if (stages == 2) {
        printf("Waiting for %.2f seconds...\n", delay_seconds);
        Sleep(static_cast<DWORD>(delay_seconds * 1000.0));
        if (!switch_monitor(monitor_index, f2_specified ? freq2 : (f_specified ? freq1 : 0),
                            r2_specified ? width2 : (r_specified ? width1 : 0),
                            r2_specified ? height2 : (r_specified ? height1 : 0))) return pause_and_exit(1, pause_seconds);
    }
    return pause_and_exit(0, pause_seconds);
}
