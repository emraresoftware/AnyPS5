#include "prx/libc/include/General.hpp"
#include "unicode/stringpiece.h"
#include "unicode/ubrk.h"
#include "unicode/unistr.h"
#include "unicode/ustring.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string_view>

namespace Icu {
std::string_view DefaultBreakRuleText(std::int32_t type);
}

namespace {

constexpr auto HostUbrkOpen = &ubrk_open;
constexpr auto HostUbrkClose = &ubrk_close;
constexpr auto HostUbrkSetText = &ubrk_setText;
constexpr auto HostUbrkSetUText = &ubrk_setUText;
constexpr auto HostUbrkCurrent = &ubrk_current;
constexpr auto HostUbrkNext = &ubrk_next;
constexpr auto HostUbrkPrevious = &ubrk_previous;
constexpr auto HostUbrkFirst = &ubrk_first;
constexpr auto HostUbrkLast = &ubrk_last;
constexpr auto HostUbrkPreceding = &ubrk_preceding;
constexpr auto HostUbrkFollowing = &ubrk_following;
constexpr auto HostUbrkGetAvailable = &ubrk_getAvailable;
constexpr auto HostUbrkCountAvailable = &ubrk_countAvailable;
constexpr auto HostUbrkIsBoundary = &ubrk_isBoundary;
constexpr auto HostUbrkGetRuleStatus = &ubrk_getRuleStatus;
constexpr auto HostUbrkGetRuleStatusVec = &ubrk_getRuleStatusVec;
constexpr auto HostUbrkGetLocaleByType = &ubrk_getLocaleByType;
constexpr auto HostUbrkOpenRules = &ubrk_openRules;
constexpr auto HostUbrkOpenBinaryRules = &ubrk_openBinaryRules;
constexpr auto HostUbrkGetBinaryRules = &ubrk_getBinaryRules;
constexpr auto HostUbrkSafeClone = &ubrk_safeClone;
constexpr auto HostUbrkClone = &ubrk_clone;
constexpr auto HostUbrkRefreshUText = &ubrk_refreshUText;
constexpr auto HostUStrToTitle = &u_strToTitle;

constexpr std::size_t BuiltinBreakTypeCount = 5;

UBreakIterator* OpenBuiltinBreakIterator(std::int32_t type, const char16_t* text, std::int32_t textLength,
                                         UErrorCode& status) {
    if (type < 0 || static_cast<std::size_t>(type) >= BuiltinBreakTypeCount) {
        status = U_ILLEGAL_ARGUMENT_ERROR;
        return nullptr;
    }
    static std::mutex cacheMutex;
    static std::array<UBreakIterator*, BuiltinBreakTypeCount> prototypes{};
    UBreakIterator* prototype = nullptr;
    {
        std::lock_guard lock(cacheMutex);
        prototype = prototypes[static_cast<std::size_t>(type)];
        if (!prototype) {
            const std::string_view utf8Rules = Icu::DefaultBreakRuleText(type);
            if (utf8Rules.empty()) {
                status = U_MISSING_RESOURCE_ERROR;
                return nullptr;
            }
            const icu::UnicodeString u16Rules =
                icu::UnicodeString::fromUTF8(icu::StringPiece(utf8Rules.data(), static_cast<std::int32_t>(utf8Rules.size())));
            UErrorCode compileStatus = U_ZERO_ERROR;
            prototype = HostUbrkOpenRules(u16Rules.getBuffer(), u16Rules.length(), nullptr, 0, nullptr, &compileStatus);
            if (U_FAILURE(compileStatus) || !prototype) {
                status = U_FAILURE(compileStatus) ? compileStatus : U_MEMORY_ALLOCATION_ERROR;
                return nullptr;
            }
            prototypes[static_cast<std::size_t>(type)] = prototype;
        }
    }
    UErrorCode cloneStatus = U_ZERO_ERROR;
    UBreakIterator* clone = HostUbrkClone(prototype, &cloneStatus);
    if (U_FAILURE(cloneStatus) || !clone) {
        status = U_FAILURE(cloneStatus) ? cloneStatus : U_MEMORY_ALLOCATION_ERROR;
        return nullptr;
    }
    if (text != nullptr) {
        HostUbrkSetText(clone, text, textLength, &cloneStatus);
        if (U_FAILURE(cloneStatus)) {
            HostUbrkClose(clone);
            status = cloneStatus;
            return nullptr;
        }
    }
    return clone;
}

}

#undef ubrk_open
#undef ubrk_close
#undef ubrk_setText
#undef ubrk_setUText
#undef ubrk_current
#undef ubrk_next
#undef ubrk_previous
#undef ubrk_first
#undef ubrk_last
#undef ubrk_preceding
#undef ubrk_following
#undef ubrk_getAvailable
#undef ubrk_countAvailable
#undef ubrk_isBoundary
#undef ubrk_getRuleStatus

#include "prx/libSceIcu/BreakIterator.hpp"

extern "C" {

UBreakIterator* APS5_VABI ubrk_open(std::int32_t type, const char* locale, const char16_t* text,
                                    std::int32_t textLength, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    if (*status > 0) return nullptr;
    UErrorCode local = U_ZERO_ERROR;
    UBreakIterator* opened = HostUbrkOpen(static_cast<UBreakIteratorType>(type), locale, text, textLength, &local);
    if (U_SUCCESS(local)) {
        if (local != U_ZERO_ERROR) *status = static_cast<std::int32_t>(local);
        return opened;
    }
    if (local == U_MISSING_RESOURCE_ERROR) {
        UErrorCode fallbackStatus = U_ZERO_ERROR;
        UBreakIterator* fallback = OpenBuiltinBreakIterator(type, text, textLength, fallbackStatus);
        if (U_FAILURE(fallbackStatus)) {
            *status = static_cast<std::int32_t>(fallbackStatus);
            return nullptr;
        }
        return fallback;
    }
    *status = static_cast<std::int32_t>(local);
    return nullptr;
}

void APS5_VABI ubrk_close(UBreakIterator* bi) {
    HostUbrkClose(bi);
}

void APS5_VABI ubrk_setText(UBreakIterator* bi, const char16_t* text, std::int32_t textLength, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    HostUbrkSetText(bi, text, textLength, reinterpret_cast<UErrorCode*>(status));
}

void APS5_VABI ubrk_setUText(UBreakIterator* bi, UText* text, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    HostUbrkSetUText(bi, text, reinterpret_cast<UErrorCode*>(status));
}

std::int32_t APS5_VABI ubrk_current(const UBreakIterator* bi) {
    return HostUbrkCurrent(bi);
}

std::int32_t APS5_VABI ubrk_next(UBreakIterator* bi) {
    return HostUbrkNext(bi);
}

std::int32_t APS5_VABI ubrk_previous(UBreakIterator* bi) {
    return HostUbrkPrevious(bi);
}

std::int32_t APS5_VABI ubrk_first(UBreakIterator* bi) {
    return HostUbrkFirst(bi);
}

std::int32_t APS5_VABI ubrk_last(UBreakIterator* bi) {
    return HostUbrkLast(bi);
}

std::int32_t APS5_VABI ubrk_preceding(UBreakIterator* bi, std::int32_t offset) {
    return HostUbrkPreceding(bi, offset);
}

std::int32_t APS5_VABI ubrk_following(UBreakIterator* bi, std::int32_t offset) {
    return HostUbrkFollowing(bi, offset);
}

const char* APS5_VABI ubrk_getAvailable(std::int32_t index) {
    return HostUbrkGetAvailable(index);
}

std::int32_t APS5_VABI ubrk_countAvailable() {
    return HostUbrkCountAvailable();
}

std::int8_t APS5_VABI ubrk_isBoundary(UBreakIterator* bi, std::int32_t offset) {
    return HostUbrkIsBoundary(bi, offset);
}

std::int32_t APS5_VABI ubrk_getRuleStatus(UBreakIterator* bi) {
    return HostUbrkGetRuleStatus(bi);
}

std::int32_t APS5_VABI ubrk_getRuleStatusVec_nid_postfix(UBreakIterator* bi, std::int32_t* fillInVec,
                                                         std::int32_t capacity, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUbrkGetRuleStatusVec(bi, fillInVec, capacity, reinterpret_cast<UErrorCode*>(status));
}

const char* APS5_VABI ubrk_getLocaleByType_nid_postfix(const UBreakIterator* bi, std::int32_t type,
                                                       std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUbrkGetLocaleByType(bi, static_cast<ULocDataLocaleType>(type), reinterpret_cast<UErrorCode*>(status));
}

UBreakIterator* APS5_VABI ubrk_openRules_nid_postfix(const char16_t* rules, std::int32_t rulesLength,
                                                     const char16_t* text, std::int32_t textLength,
                                                     UParseError* parseErr, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUbrkOpenRules(rules, rulesLength, text, textLength, parseErr, reinterpret_cast<UErrorCode*>(status));
}

UBreakIterator* APS5_VABI ubrk_openBinaryRules_nid_postfix(const std::uint8_t* binaryRules, std::int32_t rulesLength,
                                                           const char16_t* text, std::int32_t textLength,
                                                           std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUbrkOpenBinaryRules(binaryRules, rulesLength, text, textLength, reinterpret_cast<UErrorCode*>(status));
}

std::int32_t APS5_VABI ubrk_getBinaryRules_nid_postfix(UBreakIterator* bi, std::uint8_t* binaryRules,
                                                       std::int32_t rulesCapacity, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUbrkGetBinaryRules(bi, binaryRules, rulesCapacity, reinterpret_cast<UErrorCode*>(status));
}

UBreakIterator* APS5_VABI ubrk_safeClone_nid_postfix(const UBreakIterator* bi, void* stackBuffer,
                                                     std::int32_t* pBufferSize, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUbrkSafeClone(bi, stackBuffer, pBufferSize, reinterpret_cast<UErrorCode*>(status));
}

void APS5_VABI ubrk_refreshUText_nid_postfix(UBreakIterator* bi, UText* text, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    HostUbrkRefreshUText(bi, text, reinterpret_cast<UErrorCode*>(status));
}

std::int32_t APS5_VABI u_strToTitle_nid_postfix(char16_t* dest, std::int32_t destCapacity, const char16_t* src,
                                                std::int32_t srcLength, UBreakIterator* titleIter, const char* locale,
                                                std::int32_t* pErrorCode) {
    if (!pErrorCode) APS5_INVALID_ARG_EX;
    if (*pErrorCode > 0) return 0;
    if (titleIter != nullptr) {
        return HostUStrToTitle(dest, destCapacity, src, srcLength, titleIter, locale,
                               reinterpret_cast<UErrorCode*>(pErrorCode));
    }
    UErrorCode local = U_ZERO_ERROR;
    const std::int32_t direct = HostUStrToTitle(dest, destCapacity, src, srcLength, nullptr, locale, &local);
    if (local != U_MISSING_RESOURCE_ERROR) {
        if (local != U_ZERO_ERROR) *pErrorCode = static_cast<std::int32_t>(local);
        return direct;
    }
    UErrorCode fallbackStatus = U_ZERO_ERROR;
    UBreakIterator* wordIter = OpenBuiltinBreakIterator(static_cast<std::int32_t>(UBRK_WORD), nullptr, 0, fallbackStatus);
    if (U_FAILURE(fallbackStatus) || !wordIter) {
        *pErrorCode = static_cast<std::int32_t>(U_FAILURE(fallbackStatus) ? fallbackStatus : U_MEMORY_ALLOCATION_ERROR);
        return 0;
    }
    const std::int32_t result = HostUStrToTitle(dest, destCapacity, src, srcLength, wordIter, locale,
                                                reinterpret_cast<UErrorCode*>(pErrorCode));
    HostUbrkClose(wordIter);
    return result;
}

}
