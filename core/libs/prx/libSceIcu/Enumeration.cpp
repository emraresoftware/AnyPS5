#include "prx/libSceIcu/Enumeration.hpp"
#include "prx/libSceIcu/HostEnumeration.hpp"
#include "prx/libc/include/Api.hpp"
#include "prx/libc/include/General.hpp"
#include "unicode/ustring.h"
#include <cstdint>
#include <limits>

namespace {

constexpr std::int32_t UnsupportedError = 16;
constexpr std::int32_t MemoryAllocationError = 7;
constexpr std::int32_t BufferPad = 8;

struct EnumBuffer {
    std::int32_t len;
    char data;
};

void* GetEnumBuffer(UEnumeration* enumeration, std::int32_t capacity) {
    if (capacity < 0 || capacity > std::numeric_limits<std::int32_t>::max() - BufferPad) return nullptr;
    if (enumeration->baseContext != nullptr) {
        if (static_cast<EnumBuffer*>(enumeration->baseContext)->len < capacity) {
            const std::int32_t nextCapacity = capacity + BufferPad;
            void* resized = realloc_nid_postfix(enumeration->baseContext, sizeof(std::int32_t) + static_cast<std::size_t>(nextCapacity));
            if (resized == nullptr) return nullptr;
            enumeration->baseContext = resized;
            static_cast<EnumBuffer*>(enumeration->baseContext)->len = nextCapacity;
        }
    } else {
        const std::int32_t nextCapacity = capacity + BufferPad;
        enumeration->baseContext = malloc_nid_postfix(sizeof(std::int32_t) + static_cast<std::size_t>(nextCapacity));
        if (enumeration->baseContext == nullptr) return nullptr;
        static_cast<EnumBuffer*>(enumeration->baseContext)->len = nextCapacity;
    }
    return &static_cast<EnumBuffer*>(enumeration->baseContext)->data;
}

bool Failed(const UEnumeration* enumeration, std::int32_t* status) {
    if (!enumeration) return true;
    if (!status) APS5_INVALID_ARG_EX;
    return *status > 0;
}

}

extern "C" {

void APS5_VABI uenum_close_nid_postfix(UEnumeration* enumeration) {
    if (!enumeration) return;
    if (!enumeration->close) {
        free_nid_postfix(enumeration);
        return;
    }
    if (enumeration->baseContext) free_nid_postfix(enumeration->baseContext);
    enumeration->close(enumeration);
}

std::int32_t APS5_VABI uenum_count_nid_postfix(UEnumeration* enumeration, std::int32_t* status) {
    if (Failed(enumeration, status)) return -1;
    if (enumeration->count) return enumeration->count(enumeration, status);
    *status = UnsupportedError;
    return -1;
}

const char16_t* APS5_VABI uenum_unext_nid_postfix(UEnumeration* enumeration, std::int32_t* resultLength, std::int32_t* status) {
    if (Failed(enumeration, status)) return nullptr;
    if (enumeration->uNext) return enumeration->uNext(enumeration, resultLength, status);
    *status = UnsupportedError;
    return nullptr;
}

const char* APS5_VABI uenum_next_nid_postfix(UEnumeration* enumeration, std::int32_t* resultLength, std::int32_t* status) {
    if (Failed(enumeration, status)) return nullptr;
    if (!enumeration->next) {
        *status = UnsupportedError;
        return nullptr;
    }
    std::int32_t ignoredLength = 0;
    return enumeration->next(enumeration, resultLength ? resultLength : &ignoredLength, status);
}

void APS5_VABI uenum_reset_nid_postfix(UEnumeration* enumeration, std::int32_t* status) {
    if (Failed(enumeration, status)) return;
    if (enumeration->reset) enumeration->reset(enumeration, status);
    else *status = UnsupportedError;
}

const char16_t* APS5_VABI uenum_unextDefault_nid_postfix(UEnumeration* enumeration, std::int32_t* resultLength, std::int32_t* status) {
    if (!enumeration) return nullptr;
    if (!status) APS5_INVALID_ARG_EX;
    char16_t* result = nullptr;
    std::int32_t length = 0;
    if (enumeration->next) {
        const char* source = enumeration->next(enumeration, &length, status);
        if (source != nullptr) {
            result = static_cast<char16_t*>(GetEnumBuffer(enumeration, static_cast<std::int32_t>((static_cast<std::size_t>(length) + 1) * sizeof(char16_t))));
            if (!result) *status = MemoryAllocationError;
            else u_charsToUChars(source, result, length + 1);
        }
    } else {
        *status = UnsupportedError;
    }
    if (resultLength) *resultLength = length;
    return result;
}

const char* APS5_VABI uenum_nextDefault_nid_postfix(UEnumeration* enumeration, std::int32_t* resultLength, std::int32_t* status) {
    if (!enumeration) return nullptr;
    if (!status) APS5_INVALID_ARG_EX;
    if (!enumeration->uNext) {
        *status = UnsupportedError;
        return nullptr;
    }
    std::int32_t localLength = 0;
    std::int32_t* lengthPtr = resultLength ? resultLength : &localLength;
    const char16_t* source = enumeration->uNext(enumeration, lengthPtr, status);
    if (!source) return nullptr;
    char* result = static_cast<char*>(GetEnumBuffer(enumeration, *lengthPtr + 1));
    if (!result) {
        *status = MemoryAllocationError;
        return nullptr;
    }
    u_UCharsToChars(source, result, *lengthPtr + 1);
    return result;
}

UEnumeration* APS5_VABI uenum_openCharStringsEnumeration_nid_postfix(const char* const* strings, std::int32_t count, std::int32_t* status) {
    return Icu::OpenHostEnumeration(status, [&](UErrorCode* error) {
        return uenum_openCharStringsEnumeration(strings, count, error);
    }, __func__);
}

UEnumeration* APS5_VABI uenum_openUCharStringsEnumeration_nid_postfix(const char16_t* const* strings, std::int32_t count, std::int32_t* status) {
    return Icu::OpenHostEnumeration(status, [&](UErrorCode* error) {
        return uenum_openUCharStringsEnumeration(strings, count, error);
    }, __func__);
}

}
