/**
 * @file boot_app_state.c
 * @brief Storage for the three app-layer state globals
 *        (@c app_Instance_796620, @c app_Settings_7905C8,
 *        @c app_RendererState_790830).
 *
 * Zero-initialised .bss definitions. They live in boot.lib, the lowest
 * library that reads them, so hal / d3d / input and the application can
 * all reference them through @c boot/app_state.h. Also holds
 * @c gsys_GetCPUInfo_584580, the reader of @c app_Instance_796620.systemInfo.
 *
 * Original source file: app.c
 */

#include <stddef.h>

#include "boot/app_state.h"

struct app_instance         app_Instance_796620;
struct app_launch_config   *app_Settings_7905C8;
struct app_renderer_state   app_RendererState_790830;

char __fastcall gsys_GetCPUInfo_584580(struct gsys_cpu_info *cpuInfo) {
    cpuInfo->numberOfProcessors = (char)app_Instance_796620.systemInfo.numberOfProcessors;
    cpuInfo->processorType      = app_Instance_796620.systemInfo.processorType;
    cpuInfo->processorFreq      = app_Instance_796620.systemInfo.processorFreq;
    cpuInfo->field_00           = 0;
    return 0;
}
