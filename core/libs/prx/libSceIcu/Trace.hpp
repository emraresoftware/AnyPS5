#pragma once
#include "SceTypes.hpp"
#include "prx/libc/include/general/VabiMacros.hpp"
#include <cstdint>

namespace Icu {
using TraceEntryFn = void (APS5_VABI*)(const void*, std::int32_t);
using TraceExitFn = void (APS5_VABI*)(const void*, std::int32_t, const char*, VaList*);
using TraceDataFn = void (APS5_VABI*)(const void*, std::int32_t, std::int32_t, const char*, VaList*);
}

extern "C" {
void APS5_VABI utrace_setLevel_nid_postfix(std::int32_t traceLevel);
std::int32_t APS5_VABI utrace_getLevel_nid_postfix();
const char* APS5_VABI utrace_functionName_nid_postfix(std::int32_t fnNumber);
void APS5_VABI utrace_setFunctions_nid_postfix(const void* context, Icu::TraceEntryFn entry, Icu::TraceExitFn exit,
                                               Icu::TraceDataFn data);
void APS5_VABI utrace_getFunctions_nid_postfix(const void** context, Icu::TraceEntryFn* entry, Icu::TraceExitFn* exit,
                                               Icu::TraceDataFn* data);
void APS5_VABI utrace_entry_nid_postfix(std::int32_t fnNumber);
void APS5_VABI utrace_exit_nid_postfix(std::int32_t fnNumber, std::int32_t returnType, ...);
void APS5_VABI utrace_data_nid_postfix(std::int32_t fnNumber, std::int32_t level, const char* fmt, ...);
std::int32_t APS5_VABI utrace_vformat_nid_postfix(char* outBuf, std::int32_t capacity, std::int32_t indent,
                                                  const char* fmt, VaList* args);
std::int32_t APS5_VABI utrace_format_nid_postfix(char* outBuf, std::int32_t capacity, std::int32_t indent,
                                                 const char* fmt, ...);
}
