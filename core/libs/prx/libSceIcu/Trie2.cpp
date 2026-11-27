#include "prx/libSceIcu/Trie2.hpp"
#include "prx/libc/include/General.hpp"
#include "utrie2.h"
#include <cstdint>

namespace {

struct Trie2EnumBridge {
    Icu::Trie2EnumValue valueFn;
    Icu::Trie2EnumRange rangeFn;
    const void* context;
};

std::uint32_t U_CALLCONV ForwardEnumValue(const void* context, std::uint32_t value) {
    const auto& bridge = *static_cast<const Trie2EnumBridge*>(context);
    return bridge.valueFn(bridge.context, value);
}

UBool U_CALLCONV ForwardEnumRange(const void* context, UChar32 start, UChar32 end, std::uint32_t value) {
    const auto& bridge = *static_cast<const Trie2EnumBridge*>(context);
    return bridge.rangeFn(bridge.context, start, end, value);
}

}

extern "C" {

UTrie2* APS5_VABI utrie2_openFromSerialized_nid_postfix(std::int32_t valueBits, const void* data, std::int32_t length,
                                                        std::int32_t* actualLength, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return utrie2_openFromSerialized(static_cast<UTrie2ValueBits>(valueBits), data, length, actualLength,
                                     reinterpret_cast<UErrorCode*>(errorCode));
}

UTrie2* APS5_VABI utrie2_openDummy_nid_postfix(std::int32_t valueBits, std::uint32_t initialValue,
                                               std::uint32_t errorValue, std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return utrie2_openDummy(static_cast<UTrie2ValueBits>(valueBits), initialValue, errorValue,
                            reinterpret_cast<UErrorCode*>(errorCode));
}

void APS5_VABI utrie2_close_nid_postfix(UTrie2* trie) {
    utrie2_close(trie);
}

std::uint32_t APS5_VABI utrie2_get32_nid_postfix(const UTrie2* trie, std::int32_t c) {
    if (!trie) APS5_INVALID_ARG_EX;
    return utrie2_get32(trie, c);
}

std::uint32_t APS5_VABI utrie2_get32FromLeadSurrogateCodeUnit_nid_postfix(const UTrie2* trie, std::int32_t c) {
    if (!trie) APS5_INVALID_ARG_EX;
    return utrie2_get32FromLeadSurrogateCodeUnit(trie, c);
}

std::int8_t APS5_VABI utrie2_isFrozen_nid_postfix(const UTrie2* trie) {
    if (!trie) APS5_INVALID_ARG_EX;
    return utrie2_isFrozen(trie);
}

std::int32_t APS5_VABI utrie2_serialize_nid_postfix(const UTrie2* trie, void* data, std::int32_t capacity,
                                                    std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return utrie2_serialize(trie, data, capacity, reinterpret_cast<UErrorCode*>(errorCode));
}

void APS5_VABI utrie2_enum_nid_postfix(const UTrie2* trie, Icu::Trie2EnumValue enumValue, Icu::Trie2EnumRange enumRange,
                                       const void* context) {
    if (!trie || !enumRange) return;
    const Trie2EnumBridge bridge{enumValue, enumRange, context};
    utrie2_enum(trie, enumValue ? ForwardEnumValue : nullptr, ForwardEnumRange, &bridge);
}

void APS5_VABI utrie2_enumForLeadSurrogate_nid_postfix(const UTrie2* trie, std::int32_t lead,
                                                       Icu::Trie2EnumValue enumValue, Icu::Trie2EnumRange enumRange,
                                                       const void* context) {
    if (!trie || !enumRange) return;
    const Trie2EnumBridge bridge{enumValue, enumRange, context};
    utrie2_enumForLeadSurrogate(trie, lead, enumValue ? ForwardEnumValue : nullptr, ForwardEnumRange, &bridge);
}

std::int32_t APS5_VABI utrie2_internalU8NextIndex_nid_postfix(const UTrie2* trie, std::int32_t c,
                                                              const std::uint8_t* src, const std::uint8_t* limit) {
    if (!trie) APS5_INVALID_ARG_EX;
    return utrie2_internalU8NextIndex(trie, c, src, limit);
}

std::int32_t APS5_VABI utrie2_internalU8PrevIndex_nid_postfix(const UTrie2* trie, std::int32_t c,
                                                              const std::uint8_t* start, const std::uint8_t* src) {
    if (!trie) APS5_INVALID_ARG_EX;
    return utrie2_internalU8PrevIndex(trie, c, start, src);
}

}
