#include "prx/libSceIcu/HostEnumeration.hpp"
#include "prx/libc/include/General.hpp"
#include "ucln.h"
#include "ulocimp.h"
#include "unicode/ucurr.h"
#include "unicode/uloc.h"
#include <array>
#include <atomic>
#include <cstdint>

namespace {

constexpr auto HostUlocGetDisplayKeywordValue = &uloc_getDisplayKeywordValue;
constexpr auto HostUlocGetDisplayKeyword = &uloc_getDisplayKeyword;
constexpr auto HostUlocGetDisplayLanguage = &uloc_getDisplayLanguage;
constexpr auto HostUlocGetDisplayName = &uloc_getDisplayName;
constexpr auto HostUlocGetLineOrientation = &uloc_getLineOrientation;
constexpr auto HostUlocOpenKeywords = &uloc_openKeywords;
constexpr auto HostUlocimpGetKnownCanonicalized = &ulocimp_getKnownCanonicalizedLocaleForTest;
constexpr auto HostUlocimpIsCanonicalized = &ulocimp_isCanonicalizedLocaleForTest;
constexpr auto HostUclnRegisterCleanup = &ucln_registerCleanup;
constexpr auto HostUclnCleanupOne = &ucln_cleanupOne;
constexpr auto HostUcurrGetName = &ucurr_getName;
constexpr auto HostUcurrOpenISOCurrencies = &ucurr_openISOCurrencies;
constexpr auto HostUcurrForLocale = &ucurr_forLocale;
constexpr auto HostUcurrGetDefaultFractionDigits = &ucurr_getDefaultFractionDigits;
constexpr auto HostUcurrGetRoundingIncrement = &ucurr_getRoundingIncrement;
constexpr auto HostUcurrCountCurrencies = &ucurr_countCurrencies;
constexpr auto HostUcurrForLocaleAndDate = &ucurr_forLocaleAndDate;
constexpr auto HostUcurrGetDefaultFractionDigitsForUsage = &ucurr_getDefaultFractionDigitsForUsage;
constexpr auto HostUcurrGetKeywordValuesForLocale = &ucurr_getKeywordValuesForLocale;
constexpr auto HostUcurrGetNumericCode = &ucurr_getNumericCode;
constexpr auto HostUcurrGetPluralName = &ucurr_getPluralName;
constexpr auto HostUcurrGetRoundingIncrementForUsage = &ucurr_getRoundingIncrementForUsage;
constexpr auto HostUcurrIsAvailable = &ucurr_isAvailable;
constexpr auto HostUcurrRegister = &ucurr_register;
constexpr auto HostUcurrUnregister = &ucurr_unregister;

using GuestCleanupCallback = std::int8_t (APS5_VABI*)();
constexpr int CleanupSlots = static_cast<int>(UCLN_COMMON);
std::array<std::atomic<GuestCleanupCallback>, CleanupSlots> g_cleanupCallbacks{};

template <int Slot>
UBool U_CALLCONV CleanupTrampoline() {
    const auto cb = g_cleanupCallbacks[Slot].exchange(nullptr);
    return cb ? static_cast<UBool>(cb()) : 1;
}

template <std::size_t... Indices>
constexpr std::array<cleanupFunc*, sizeof...(Indices)> MakeCleanupTrampolines(std::index_sequence<Indices...>) {
    return {&CleanupTrampoline<static_cast<int>(Indices)>...};
}

constexpr auto g_cleanupTrampolines = MakeCleanupTrampolines(std::make_index_sequence<CleanupSlots>{});

}

#undef ucurr_getName
#undef ucurr_openISOCurrencies

#include "prx/libSceIcu/LocaleAndCurrency.hpp"

extern "C" {

std::int32_t APS5_VABI uloc_getDisplayKeywordValue_nid_postfix(const char* locale, const char* keyword,
                                                               const char* displayLocale, char16_t* dest,
                                                               std::int32_t destCapacity, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUlocGetDisplayKeywordValue(locale, keyword, displayLocale, dest, destCapacity,
                                          reinterpret_cast<UErrorCode*>(status));
}

std::int32_t APS5_VABI uloc_getDisplayKeyword_nid_postfix(const char* keyword, const char* displayLocale,
                                                          char16_t* dest, std::int32_t destCapacity,
                                                          std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUlocGetDisplayKeyword(keyword, displayLocale, dest, destCapacity, reinterpret_cast<UErrorCode*>(status));
}

std::int32_t APS5_VABI uloc_getDisplayLanguage_nid_postfix(const char* locale, const char* displayLocale,
                                                           char16_t* language, std::int32_t languageCapacity,
                                                           std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUlocGetDisplayLanguage(locale, displayLocale, language, languageCapacity,
                                      reinterpret_cast<UErrorCode*>(status));
}

std::int32_t APS5_VABI uloc_getDisplayName_nid_postfix(const char* localeID, const char* inLocaleID, char16_t* result,
                                                       std::int32_t maxResultSize, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    return HostUlocGetDisplayName(localeID, inLocaleID, result, maxResultSize, reinterpret_cast<UErrorCode*>(err));
}

std::int32_t APS5_VABI uloc_getLineOrientation_nid_postfix(const char* localeId, std::int32_t* status) {
    if (!status || *status > 0) return ULOC_LAYOUT_UNKNOWN;
    UErrorCode local = U_ZERO_ERROR;
    const auto result = HostUlocGetLineOrientation(localeId, &local);
    if (U_SUCCESS(local)) {
        if (local != U_ZERO_ERROR) *status = static_cast<std::int32_t>(local);
        return static_cast<std::int32_t>(result);
    }
    if (local == U_MISSING_RESOURCE_ERROR) return ULOC_LAYOUT_TTB;
    *status = static_cast<std::int32_t>(local);
    return static_cast<std::int32_t>(result);
}

UEnumeration* APS5_VABI uloc_openKeywords_nid_postfix(const char* localeID, std::int32_t* status) {
    return Icu::OpenHostEnumeration(
        status,
        [localeID](UErrorCode* local) -> UEnumeration* { return HostUlocOpenKeywords(localeID, local); },
        __func__);
}

const char* const* APS5_VABI ulocimp_getKnownCanonicalizedLocaleForTest_nid_postfix(std::int32_t* length) {
    if (!length) APS5_INVALID_ARG_EX;
    return HostUlocimpGetKnownCanonicalized(*length);
}

std::int8_t APS5_VABI ulocimp_isCanonicalizedLocaleForTest_nid_postfix(const char* localeName) {
    return HostUlocimpIsCanonicalized(localeName) ? 1 : 0;
}

void APS5_VABI ucln_registerCleanup_nid_postfix(std::int32_t type, Icu::CleanupCallback func) {
    if (type <= static_cast<std::int32_t>(UCLN_START) || type >= CleanupSlots) return;
    g_cleanupCallbacks[static_cast<std::size_t>(type)].store(func);
    HostUclnRegisterCleanup(static_cast<ECleanupLibraryType>(type),
                            func ? g_cleanupTrampolines[static_cast<std::size_t>(type)] : nullptr);
}

void APS5_VABI ucln_cleanupOne_nid_postfix(std::int32_t type) {
    if (type <= static_cast<std::int32_t>(UCLN_START) || type >= CleanupSlots) return;
    HostUclnCleanupOne(static_cast<ECleanupLibraryType>(type));
}

const char16_t* APS5_VABI ucurr_getName(const char16_t* currency, const char* locale, std::int32_t nameStyle,
                                        std::int8_t* isChoiceFormat, std::int32_t* len, std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrGetName(currency, locale, static_cast<UCurrNameStyle>(nameStyle), isChoiceFormat, len,
                            reinterpret_cast<UErrorCode*>(ec));
}

UEnumeration* APS5_VABI ucurr_openISOCurrencies(std::uint32_t currType, std::int32_t* pErrorCode) {
    return Icu::OpenHostEnumeration(
        pErrorCode,
        [currType](UErrorCode* local) -> UEnumeration* { return HostUcurrOpenISOCurrencies(currType, local); },
        __func__);
}

std::int32_t APS5_VABI ucurr_forLocale_nid_postfix(const char* locale, char16_t* buff, std::int32_t buffCapacity,
                                                   std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrForLocale(locale, buff, buffCapacity, reinterpret_cast<UErrorCode*>(ec));
}

std::int32_t APS5_VABI ucurr_getDefaultFractionDigits_nid_postfix(const char16_t* currency, std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrGetDefaultFractionDigits(currency, reinterpret_cast<UErrorCode*>(ec));
}

double APS5_VABI ucurr_getRoundingIncrement_nid_postfix(const char16_t* currency, std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrGetRoundingIncrement(currency, reinterpret_cast<UErrorCode*>(ec));
}

std::int32_t APS5_VABI ucurr_countCurrencies_nid_postfix(const char* locale, double date, std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrCountCurrencies(locale, date, reinterpret_cast<UErrorCode*>(ec));
}

std::int32_t APS5_VABI ucurr_forLocaleAndDate_nid_postfix(const char* locale, double date, std::int32_t index,
                                                          char16_t* buff, std::int32_t buffCapacity, std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrForLocaleAndDate(locale, date, index, buff, buffCapacity, reinterpret_cast<UErrorCode*>(ec));
}

std::int32_t APS5_VABI ucurr_getDefaultFractionDigitsForUsage_nid_postfix(const char16_t* currency, std::int32_t usage,
                                                                          std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrGetDefaultFractionDigitsForUsage(currency, static_cast<UCurrencyUsage>(usage),
                                                     reinterpret_cast<UErrorCode*>(ec));
}

UEnumeration* APS5_VABI ucurr_getKeywordValuesForLocale_nid_postfix(const char* key, const char* locale,
                                                                    std::int8_t commonlyUsed, std::int32_t* status) {
    return Icu::OpenHostEnumeration(
        status,
        [key, locale, commonlyUsed](UErrorCode* local) -> UEnumeration* {
            return HostUcurrGetKeywordValuesForLocale(key, locale, commonlyUsed, local);
        },
        __func__);
}

std::int32_t APS5_VABI ucurr_getNumericCode_nid_postfix(const char16_t* currency) {
    return HostUcurrGetNumericCode(currency);
}

const char16_t* APS5_VABI ucurr_getPluralName_nid_postfix(const char16_t* currency, const char* locale,
                                                          std::int8_t* isChoiceFormat, const char* pluralCount,
                                                          std::int32_t* len, std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrGetPluralName(currency, locale, isChoiceFormat, pluralCount, len,
                                  reinterpret_cast<UErrorCode*>(ec));
}

double APS5_VABI ucurr_getRoundingIncrementForUsage_nid_postfix(const char16_t* currency, std::int32_t usage,
                                                                std::int32_t* ec) {
    if (!ec) APS5_INVALID_ARG_EX;
    return HostUcurrGetRoundingIncrementForUsage(currency, static_cast<UCurrencyUsage>(usage),
                                                 reinterpret_cast<UErrorCode*>(ec));
}

std::int8_t APS5_VABI ucurr_isAvailable_nid_postfix(const char16_t* isoCode, double from, double to,
                                                    std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    return HostUcurrIsAvailable(isoCode, from, to, reinterpret_cast<UErrorCode*>(errorCode));
}

const void* APS5_VABI ucurr_register_nid_postfix(const char16_t* isoCode, const char* locale, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUcurrRegister(isoCode, locale, reinterpret_cast<UErrorCode*>(status));
}

std::int8_t APS5_VABI ucurr_unregister_nid_postfix(const void* key, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUcurrUnregister(key, reinterpret_cast<UErrorCode*>(status));
}

}
