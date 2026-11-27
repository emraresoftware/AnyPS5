#include "prx/libSceIcu/Configuration.hpp"
#include "prx/libc/include/General.hpp"
#include "unicode/utext.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <unordered_set>

namespace {

constexpr auto HostClose = &utext_close;
constexpr auto HostOpenUChars = &utext_openUChars;
constexpr auto HostOpenUTF8 = &utext_openUTF8;
constexpr auto HostSetup = &utext_setup;
constexpr auto HostClone = &utext_clone;
constexpr auto HostEquals = &utext_equals;
constexpr auto HostNativeLength = &utext_nativeLength;
constexpr auto HostIsLengthExpensive = &utext_isLengthExpensive;
constexpr auto HostChar32At = &utext_char32At;
constexpr auto HostCurrent32 = &utext_current32;
constexpr auto HostNext32 = &utext_next32;
constexpr auto HostPrevious32 = &utext_previous32;
constexpr auto HostNext32From = &utext_next32From;
constexpr auto HostPrevious32From = &utext_previous32From;
constexpr auto HostGetNativeIndex = &utext_getNativeIndex;
constexpr auto HostSetNativeIndex = &utext_setNativeIndex;
constexpr auto HostMoveIndex32 = &utext_moveIndex32;
constexpr auto HostGetPreviousNativeIndex = &utext_getPreviousNativeIndex;
constexpr auto HostExtract = &utext_extract;
constexpr auto HostIsWritable = &utext_isWritable;
constexpr auto HostHasMetaData = &utext_hasMetaData;
constexpr auto HostReplace = &utext_replace;
constexpr auto HostCopy = &utext_copy;
constexpr auto HostFreeze = &utext_freeze;

constexpr std::uint32_t UtextMagic = 0x345ad82c;
constexpr std::int32_t UtextHeapAllocated = 1;
constexpr std::int32_t UtextExtraHeapAllocated = 2;
constexpr std::int32_t UtextOpen = 4;
constexpr std::size_t MagicOffset = 0;
constexpr std::size_t FlagsOffset = 4;
constexpr std::size_t ExtraSizeOffset = 24;
constexpr std::size_t FunctionsOffset = 56;
constexpr std::size_t ExtraOffset = 64;
constexpr std::size_t CloseOffset = 80;

using CloseFunction = void (APS5_VABI*)(UText*);

std::mutex g_utextMutex;
std::unordered_set<UText*> g_hostUtexts;

void TrackHostUText(UText* ut) {
    if (!ut) return;
    std::lock_guard lock(g_utextMutex);
    g_hostUtexts.insert(ut);
}

bool UntrackHostUText(UText* ut) {
    std::lock_guard lock(g_utextMutex);
    return g_hostUtexts.erase(ut) != 0;
}

template <typename T>
T Field(const UText* text, std::size_t offset) {
    T value{};
    std::memcpy(&value, reinterpret_cast<const std::uint8_t*>(text) + offset, sizeof(value));
    return value;
}

template <typename T>
void SetField(UText* text, std::size_t offset, T value) {
    std::memcpy(reinterpret_cast<std::uint8_t*>(text) + offset, &value, sizeof(value));
}

}

#undef utext_close
#undef utext_openUChars
#undef utext_setup

#include "prx/libSceIcu/UText.hpp"
#include "prx/libSceIcu/RecoveredSignatures.hpp"

extern "C" {

UText* APS5_VABI utext_close(UText* ut) {
    if (!ut) return nullptr;
    if (UntrackHostUText(ut)) {
        return HostClose(ut);
    }
    if (Field<std::uint32_t>(ut, MagicOffset) != UtextMagic || (Field<std::int32_t>(ut, FlagsOffset) & UtextOpen) == 0) return ut;
    const auto* functions = Field<const std::uint8_t*>(ut, FunctionsOffset);
    CloseFunction close = nullptr;
    std::memcpy(&close, functions + CloseOffset, sizeof(close));
    if (close != nullptr) close(ut);
    std::int32_t flags = Field<std::int32_t>(ut, FlagsOffset) & ~UtextOpen;
    SetField<std::int32_t>(ut, FlagsOffset, flags);
    if ((flags & UtextExtraHeapAllocated) != 0) {
        IcuReleaseMemory_nid_no_patch(Field<void*>(ut, ExtraOffset));
        SetField<void*>(ut, ExtraOffset, nullptr);
        flags = Field<std::int32_t>(ut, FlagsOffset) & ~UtextExtraHeapAllocated;
        SetField<std::int32_t>(ut, FlagsOffset, flags);
        SetField<std::int32_t>(ut, ExtraSizeOffset, 0);
    }
    SetField<const void*>(ut, FunctionsOffset, nullptr);
    if ((flags & UtextHeapAllocated) != 0) {
        SetField<std::uint32_t>(ut, MagicOffset, 0);
        IcuReleaseMemory_nid_no_patch(ut);
        return nullptr;
    }
    return ut;
}

UText* APS5_VABI utext_openUChars(UText* ut, const char16_t* s, std::int64_t length, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UText* opened = HostOpenUChars(ut, s, length, reinterpret_cast<UErrorCode*>(status));
    if (opened && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostUText(opened);
    return opened;
}

UText* APS5_VABI utext_setup(UText* ut, std::int32_t extraSpace, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UText* opened = HostSetup(ut, extraSpace, reinterpret_cast<UErrorCode*>(status));
    if (opened && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostUText(opened);
    return opened;
}

UText* APS5_VABI utext_openUTF8_nid_postfix(UText* ut, const char* s, std::int64_t length, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UText* opened = HostOpenUTF8(ut, s, length, reinterpret_cast<UErrorCode*>(status));
    if (opened && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostUText(opened);
    return opened;
}

UText* APS5_VABI utext_clone_nid_postfix(UText* dest, const UText* src, std::int8_t deep, std::int8_t readOnly,
                                         std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UText* cloned = HostClone(dest, src, deep, readOnly, reinterpret_cast<UErrorCode*>(status));
    if (cloned && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostUText(cloned);
    return cloned;
}

std::int8_t APS5_VABI utext_equals_nid_postfix(const UText* a, const UText* b) {
    return HostEquals(a, b);
}

std::int64_t APS5_VABI utext_nativeLength_nid_postfix(UText* ut) {
    return HostNativeLength(ut);
}

std::int8_t APS5_VABI utext_isLengthExpensive_nid_postfix(const UText* ut) {
    return HostIsLengthExpensive(ut);
}

std::int32_t APS5_VABI utext_char32At_nid_postfix(UText* ut, std::int64_t nativeIndex) {
    return HostChar32At(ut, nativeIndex);
}

std::int32_t APS5_VABI utext_current32_nid_postfix(UText* ut) {
    return HostCurrent32(ut);
}

std::int32_t APS5_VABI utext_next32_nid_postfix(UText* ut) {
    return HostNext32(ut);
}

std::int32_t APS5_VABI utext_previous32_nid_postfix(UText* ut) {
    return HostPrevious32(ut);
}

std::int32_t APS5_VABI utext_next32From_nid_postfix(UText* ut, std::int64_t nativeIndex) {
    return HostNext32From(ut, nativeIndex);
}

std::int32_t APS5_VABI utext_previous32From_nid_postfix(UText* ut, std::int64_t nativeIndex) {
    return HostPrevious32From(ut, nativeIndex);
}

std::int64_t APS5_VABI utext_getNativeIndex_nid_postfix(const UText* ut) {
    return HostGetNativeIndex(ut);
}

void APS5_VABI utext_setNativeIndex_nid_postfix(UText* ut, std::int64_t nativeIndex) {
    HostSetNativeIndex(ut, nativeIndex);
}

std::int8_t APS5_VABI utext_moveIndex32_nid_postfix(UText* ut, std::int32_t delta) {
    return HostMoveIndex32(ut, delta);
}

std::int64_t APS5_VABI utext_getPreviousNativeIndex_nid_postfix(UText* ut) {
    return HostGetPreviousNativeIndex(ut);
}

std::int32_t APS5_VABI utext_extract_nid_postfix(UText* ut, std::int64_t nativeStart, std::int64_t nativeLimit,
                                                 char16_t* dest, std::int32_t destCapacity, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostExtract(ut, nativeStart, nativeLimit, dest, destCapacity, reinterpret_cast<UErrorCode*>(status));
}

std::int8_t APS5_VABI utext_isWritable_nid_postfix(const UText* ut) {
    return HostIsWritable(ut);
}

std::int8_t APS5_VABI utext_hasMetaData_nid_postfix(const UText* ut) {
    return HostHasMetaData(ut);
}

std::int32_t APS5_VABI utext_replace_nid_postfix(UText* ut, std::int64_t nativeStart, std::int64_t nativeLimit,
                                                 const char16_t* replacementText, std::int32_t replacementLength,
                                                 std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostReplace(ut, nativeStart, nativeLimit, replacementText, replacementLength,
                       reinterpret_cast<UErrorCode*>(status));
}

void APS5_VABI utext_copy_nid_postfix(UText* ut, std::int64_t nativeStart, std::int64_t nativeLimit,
                                      std::int64_t destIndex, std::int8_t move, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    HostCopy(ut, nativeStart, nativeLimit, destIndex, move, reinterpret_cast<UErrorCode*>(status));
}

void APS5_VABI utext_freeze_nid_postfix(UText* ut) {
    HostFreeze(ut);
}

}
