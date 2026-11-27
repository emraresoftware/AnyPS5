#include "prx/libSceIcu/CharNames.hpp"
#include "prx/libc/include/General.hpp"
#include "unicode/uchar.h"
#include "uprops.h"
#include "uset_imp.h"
#include <cstdint>

namespace {

struct EnumNamesBridge {
    Icu::EnumCharNamesFn fn;
    void* context;
};

UBool U_CALLCONV ForwardEnumCharNames(void* context, UChar32 code, UCharNameChoice nameChoice, const char* name,
                                      std::int32_t length) {
    const auto& bridge = *static_cast<const EnumNamesBridge*>(context);
    return bridge.fn(bridge.context, code, static_cast<std::int32_t>(nameChoice), name, length);
}

void U_CALLCONV ForwardAdd(USet* set, UChar32 c) {
    const auto* guest = reinterpret_cast<const Icu::GuestSetAdder*>(set);
    if (guest->add) guest->add(guest->set, c);
}

void U_CALLCONV ForwardAddRange(USet* set, UChar32 start, UChar32 end) {
    const auto* guest = reinterpret_cast<const Icu::GuestSetAdder*>(set);
    if (guest->addRange) guest->addRange(guest->set, start, end);
}

void U_CALLCONV ForwardAddString(USet* set, const UChar* str, std::int32_t length) {
    const auto* guest = reinterpret_cast<const Icu::GuestSetAdder*>(set);
    if (guest->addString) guest->addString(guest->set, str, length);
}

void U_CALLCONV ForwardRemove(USet* set, UChar32 c) {
    const auto* guest = reinterpret_cast<const Icu::GuestSetAdder*>(set);
    if (guest->remove) guest->remove(guest->set, c);
}

void U_CALLCONV ForwardRemoveRange(USet* set, UChar32 start, UChar32 end) {
    const auto* guest = reinterpret_cast<const Icu::GuestSetAdder*>(set);
    if (guest->removeRange) guest->removeRange(guest->set, start, end);
}

}

extern "C" {

std::int32_t APS5_VABI u_charName_nid_postfix(std::int32_t code, std::int32_t nameChoice, char* buffer,
                                              std::int32_t bufferLength, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return u_charName(code, static_cast<UCharNameChoice>(nameChoice), buffer, bufferLength,
                      reinterpret_cast<UErrorCode*>(errorCode));
}

std::int32_t APS5_VABI u_charFromName_nid_postfix(std::int32_t nameChoice, const char* name, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return u_charFromName(static_cast<UCharNameChoice>(nameChoice), name, reinterpret_cast<UErrorCode*>(errorCode));
}

void APS5_VABI u_enumCharNames_nid_postfix(std::int32_t start, std::int32_t limit, Icu::EnumCharNamesFn fn,
                                           void* context, std::int32_t nameChoice, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    EnumNamesBridge bridge{fn, context};
    u_enumCharNames(start, limit, fn ? ForwardEnumCharNames : nullptr, fn ? &bridge : nullptr,
                    static_cast<UCharNameChoice>(nameChoice), reinterpret_cast<UErrorCode*>(errorCode));
}

std::int32_t APS5_VABI uprv_getMaxCharNameLength_nid_postfix() {
    return uprv_getMaxCharNameLength();
}

void APS5_VABI uprv_getCharNameCharacters_nid_postfix(const Icu::GuestSetAdder* sa) {
    if (!sa) return;
    USetAdder hostAdder{};
    hostAdder.set = reinterpret_cast<USet*>(const_cast<Icu::GuestSetAdder*>(sa));
    hostAdder.add = ForwardAdd;
    hostAdder.addRange = ForwardAddRange;
    hostAdder.addString = ForwardAddString;
    hostAdder.remove = ForwardRemove;
    hostAdder.removeRange = ForwardRemoveRange;
    uprv_getCharNameCharacters(&hostAdder);
}

}
