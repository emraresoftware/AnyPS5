#include "prx/libSceIcu/UprvHelpers.hpp"
#include "prx/libc/include/General.hpp"
#include "propname.h"
#include "putilimp.h"
#include "uarrsort.h"
#include "ustrfmt.h"
#include <cstdint>

namespace {

struct ComparatorBridge {
    Icu::ComparatorFn fn;
    const void* context;
};

std::int32_t U_CALLCONV ForwardComparator(const void* context, const void* left, const void* right) {
    const auto& bridge = *static_cast<const ComparatorBridge*>(context);
    return bridge.fn(bridge.context, left, right);
}

}

extern "C" {

std::int32_t APS5_VABI uprv_compareASCIIPropertyNames_nid_postfix(const char* name1, const char* name2) {
    return uprv_compareASCIIPropertyNames(name1, name2);
}

std::int32_t APS5_VABI uprv_itou_nid_postfix(char16_t* buffer, std::int32_t capacity, std::uint32_t value,
                                             std::uint32_t radix, std::int32_t minwidth) {
    return uprv_itou(buffer, capacity, value, radix, minwidth);
}

std::int8_t APS5_VABI uprv_pathIsAbsolute_nid_postfix(const char* path) {
    return uprv_pathIsAbsolute(path);
}

void APS5_VABI uprv_sortArray_nid_postfix(void* array, std::int32_t length, std::int32_t itemSize,
                                          Icu::ComparatorFn cmp, const void* context, std::int8_t sortStable,
                                          std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    const ComparatorBridge bridge{cmp, context};
    uprv_sortArray(array, length, itemSize, cmp ? ForwardComparator : nullptr, cmp ? &bridge : nullptr, sortStable,
                   reinterpret_cast<UErrorCode*>(errorCode));
}

std::int32_t APS5_VABI uprv_stableBinarySearch_nid_postfix(char* array, std::int32_t length, void* item,
                                                           std::int32_t itemSize, Icu::ComparatorFn cmp,
                                                           const void* context) {
    const ComparatorBridge bridge{cmp, context};
    return uprv_stableBinarySearch(array, length, item, itemSize, cmp ? ForwardComparator : nullptr,
                                   cmp ? &bridge : nullptr);
}

std::int32_t APS5_VABI uprv_timezone_nid_postfix() {
    return uprv_timezone();
}

const char* APS5_VABI uprv_tzname_nid_postfix(int index) {
    return uprv_tzname(index);
}

void APS5_VABI uprv_tzset_nid_postfix() {
    uprv_tzset();
}

}
