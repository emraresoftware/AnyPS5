#pragma once
#include "prx/libc/include/general/VabiMacros.hpp"
#include <cstdint>

struct USet;

namespace Icu {
using EnumCharNamesFn = std::int8_t (APS5_VABI*)(void*, std::int32_t, std::int32_t, const char*, std::int32_t);
using SetAddFn = void (APS5_VABI*)(USet*, std::int32_t);
using SetAddRangeFn = void (APS5_VABI*)(USet*, std::int32_t, std::int32_t);
using SetAddStringFn = void (APS5_VABI*)(USet*, const char16_t*, std::int32_t);
using SetRemoveFn = void (APS5_VABI*)(USet*, std::int32_t);
using SetRemoveRangeFn = void (APS5_VABI*)(USet*, std::int32_t, std::int32_t);

struct GuestSetAdder {
    USet* set;
    SetAddFn add;
    SetAddRangeFn addRange;
    SetAddStringFn addString;
    SetRemoveFn remove;
    SetRemoveRangeFn removeRange;
};
}

extern "C" {
std::int32_t APS5_VABI u_charName_nid_postfix(std::int32_t code, std::int32_t nameChoice, char* buffer,
                                              std::int32_t bufferLength, std::int32_t* errorCode);
std::int32_t APS5_VABI u_charFromName_nid_postfix(std::int32_t nameChoice, const char* name, std::int32_t* errorCode);
void APS5_VABI u_enumCharNames_nid_postfix(std::int32_t start, std::int32_t limit, Icu::EnumCharNamesFn fn,
                                           void* context, std::int32_t nameChoice, std::int32_t* errorCode);
std::int32_t APS5_VABI uprv_getMaxCharNameLength_nid_postfix();
void APS5_VABI uprv_getCharNameCharacters_nid_postfix(const Icu::GuestSetAdder* sa);
}
