#pragma once
#include "prx/libc/include/general/VabiMacros.hpp"
#include <cstdint>

struct UEnumeration;

namespace Icu {
using CleanupCallback = std::int8_t (APS5_VABI*)();
}

extern "C" {
std::int32_t APS5_VABI uloc_getDisplayKeywordValue_nid_postfix(const char* locale, const char* keyword,
                                                               const char* displayLocale, char16_t* dest,
                                                               std::int32_t destCapacity, std::int32_t* status);
std::int32_t APS5_VABI uloc_getDisplayKeyword_nid_postfix(const char* keyword, const char* displayLocale,
                                                          char16_t* dest, std::int32_t destCapacity,
                                                          std::int32_t* status);
std::int32_t APS5_VABI uloc_getDisplayLanguage_nid_postfix(const char* locale, const char* displayLocale,
                                                           char16_t* language, std::int32_t languageCapacity,
                                                           std::int32_t* status);
std::int32_t APS5_VABI uloc_getDisplayName_nid_postfix(const char* localeID, const char* inLocaleID, char16_t* result,
                                                       std::int32_t maxResultSize, std::int32_t* err);
std::int32_t APS5_VABI uloc_getLineOrientation_nid_postfix(const char* localeId, std::int32_t* status);
UEnumeration* APS5_VABI uloc_openKeywords_nid_postfix(const char* localeID, std::int32_t* status);
const char* const* APS5_VABI ulocimp_getKnownCanonicalizedLocaleForTest_nid_postfix(std::int32_t* length);
std::int8_t APS5_VABI ulocimp_isCanonicalizedLocaleForTest_nid_postfix(const char* localeName);
void APS5_VABI ucln_registerCleanup_nid_postfix(std::int32_t type, Icu::CleanupCallback func);
void APS5_VABI ucln_cleanupOne_nid_postfix(std::int32_t type);
const char16_t* APS5_VABI ucurr_getName(const char16_t* currency, const char* locale, std::int32_t nameStyle,
                                        std::int8_t* isChoiceFormat, std::int32_t* len, std::int32_t* ec);
UEnumeration* APS5_VABI ucurr_openISOCurrencies(std::uint32_t currType, std::int32_t* pErrorCode);
std::int32_t APS5_VABI ucurr_forLocale_nid_postfix(const char* locale, char16_t* buff, std::int32_t buffCapacity,
                                                   std::int32_t* ec);
std::int32_t APS5_VABI ucurr_getDefaultFractionDigits_nid_postfix(const char16_t* currency, std::int32_t* ec);
double APS5_VABI ucurr_getRoundingIncrement_nid_postfix(const char16_t* currency, std::int32_t* ec);
std::int32_t APS5_VABI ucurr_countCurrencies_nid_postfix(const char* locale, double date, std::int32_t* ec);
std::int32_t APS5_VABI ucurr_forLocaleAndDate_nid_postfix(const char* locale, double date, std::int32_t index,
                                                          char16_t* buff, std::int32_t buffCapacity, std::int32_t* ec);
std::int32_t APS5_VABI ucurr_getDefaultFractionDigitsForUsage_nid_postfix(const char16_t* currency, std::int32_t usage,
                                                                          std::int32_t* ec);
UEnumeration* APS5_VABI ucurr_getKeywordValuesForLocale_nid_postfix(const char* key, const char* locale,
                                                                    std::int8_t commonlyUsed, std::int32_t* status);
std::int32_t APS5_VABI ucurr_getNumericCode_nid_postfix(const char16_t* currency);
const char16_t* APS5_VABI ucurr_getPluralName_nid_postfix(const char16_t* currency, const char* locale,
                                                          std::int8_t* isChoiceFormat, const char* pluralCount,
                                                          std::int32_t* len, std::int32_t* ec);
double APS5_VABI ucurr_getRoundingIncrementForUsage_nid_postfix(const char16_t* currency, std::int32_t usage,
                                                                std::int32_t* ec);
std::int8_t APS5_VABI ucurr_isAvailable_nid_postfix(const char16_t* isoCode, double from, double to,
                                                    std::int32_t* errorCode);
const void* APS5_VABI ucurr_register_nid_postfix(const char16_t* isoCode, const char* locale, std::int32_t* status);
std::int8_t APS5_VABI ucurr_unregister_nid_postfix(const void* key, std::int32_t* status);
}
