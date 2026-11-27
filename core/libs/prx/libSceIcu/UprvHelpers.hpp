#pragma once
#include "prx/libc/include/general/VabiMacros.hpp"
#include <cstdint>

namespace Icu {
using ComparatorFn = std::int32_t (APS5_VABI*)(const void*, const void*, const void*);
}

extern "C" {
std::int32_t APS5_VABI uprv_compareASCIIPropertyNames_nid_postfix(const char* name1, const char* name2);
std::int32_t APS5_VABI uprv_itou_nid_postfix(char16_t* buffer, std::int32_t capacity, std::uint32_t value,
                                             std::uint32_t radix, std::int32_t minwidth);
std::int8_t APS5_VABI uprv_pathIsAbsolute_nid_postfix(const char* path);
void APS5_VABI uprv_sortArray_nid_postfix(void* array, std::int32_t length, std::int32_t itemSize,
                                          Icu::ComparatorFn cmp, const void* context, std::int8_t sortStable,
                                          std::int32_t* errorCode);
std::int32_t APS5_VABI uprv_stableBinarySearch_nid_postfix(char* array, std::int32_t length, void* item,
                                                           std::int32_t itemSize, Icu::ComparatorFn cmp,
                                                           const void* context);
std::int32_t APS5_VABI uprv_timezone_nid_postfix();
const char* APS5_VABI uprv_tzname_nid_postfix(int index);
void APS5_VABI uprv_tzset_nid_postfix();
}
