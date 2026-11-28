#include "prx/libSceIcu/libSceIcu.hpp"
#include "prx/libc/include/ApplicationHeap.hpp"
#include "prx/libc/include/Shutdown.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int g_cleanupCalls = 0;

std::int8_t APS5_VABI TestCleanupCallback() {
    ++g_cleanupCalls;
    return 1;
}

void TestLocaleAndCleanup() {
    std::int32_t status = 0;
    UEnumeration* keywords = uloc_openKeywords_nid_postfix("en_US@calendar=gregorian;currency=USD", &status);
    Require(status == 0 && keywords != nullptr, "uloc_openKeywords failed");
    Require(uenum_count_nid_postfix(keywords, &status) == 2 && status == 0, "uloc_openKeywords count mismatch");
    std::int32_t kwLen = 0;
    const char* first = uenum_next_nid_postfix(keywords, &kwLen, &status);
    Require(status == 0 && first != nullptr && std::strcmp(first, "calendar") == 0, "first keyword mismatch");
    uenum_close_nid_postfix(keywords);

    char16_t buf[64]{};
    const auto dispLang = uloc_getDisplayLanguage_nid_postfix("en_US", "en_US", buf, 64, &status);
    Require(status <= 0 && dispLang > 0, "uloc_getDisplayLanguage failed");
    status = 0;
    const auto dispKw = uloc_getDisplayKeyword_nid_postfix("calendar", "en_US", buf, 64, &status);
    Require(status <= 0 && dispKw > 0, "uloc_getDisplayKeyword failed");
    status = 0;
    const auto dispKwVal = uloc_getDisplayKeywordValue_nid_postfix("en_US@calendar=gregorian", "calendar", "en_US", buf, 64, &status);
    Require(status <= 0 && dispKwVal > 0, "uloc_getDisplayKeywordValue failed");
    status = 0;
    const auto dispName = uloc_getDisplayName_nid_postfix("en_US", "en_US", buf, 64, &status);
    Require(status <= 0 && dispName > 0, "uloc_getDisplayName failed");

    status = 0;
    const auto lineOri = uloc_getLineOrientation_nid_postfix("en_US", &status);
    Require(status <= 0 && lineOri == 2, "uloc_getLineOrientation failed");

    std::int32_t knownCount = 0;
    const char* const* known = ulocimp_getKnownCanonicalizedLocaleForTest_nid_postfix(&knownCount);
    Require(known != nullptr && knownCount > 0 && known[0] != nullptr, "ulocimp_getKnownCanonicalizedLocaleForTest failed");
    const auto canonKnown = ulocimp_isCanonicalizedLocaleForTest_nid_postfix(known[0]);
    Require(canonKnown == 0 || canonKnown == 1, "ulocimp_isCanonicalizedLocaleForTest invalid bool");
    Require(ulocimp_isCanonicalizedLocaleForTest_nid_postfix("en_US_POSIX_INVALID") == 0, "ulocimp_isCanonicalizedLocaleForTest invalid locale");

    g_cleanupCalls = 0;
    ucln_registerCleanup_nid_postfix(1, TestCleanupCallback);
    ucln_cleanupOne_nid_postfix(1);
    Require(g_cleanupCalls == 1, "ucln_registerCleanup/ucln_cleanupOne failed");
    ucln_cleanupOne_nid_postfix(1);
    Require(g_cleanupCalls == 1, "ucln_cleanupOne should clear registered callback");
}

void TestCurrency() {
    std::int32_t status = 0;
    const void* regKey = ucurr_register_nid_postfix(u"TRY", "tr_TR", &status);
    Require(status == 0 && regKey != nullptr, "ucurr_register failed");

    char16_t code[8]{};
    const auto codeLen = ucurr_forLocale_nid_postfix("tr_TR", code, 8, &status);
    Require(status <= 0 && codeLen == 3 && code[0] == u'T' && code[1] == u'R' && code[2] == u'Y', "ucurr_forLocale mismatch");

    char16_t kwCode[8]{};
    status = 0;
    const auto kwCodeLen = ucurr_forLocale_nid_postfix("en_US@currency=EUR", kwCode, 8, &status);
    Require(status <= 0 && kwCodeLen == 3 && kwCode[0] == u'E' && kwCode[1] == u'U' && kwCode[2] == u'R',
            "ucurr_forLocale keyword currency mismatch");

    status = 0;
    const auto frac = ucurr_getDefaultFractionDigits_nid_postfix(u"TRY", &status);
    Require((status <= 0 || status == 2) && frac == 2, "ucurr_getDefaultFractionDigits failed");
    status = 0;
    const auto fracUsage = ucurr_getDefaultFractionDigitsForUsage_nid_postfix(u"TRY", 0, &status);
    Require((status <= 0 || status == 2) && fracUsage == 2, "ucurr_getDefaultFractionDigitsForUsage failed");
    status = 0;
    const auto badUsageFrac = ucurr_getDefaultFractionDigitsForUsage_nid_postfix(u"TRY", 99, &status);
    Require(status == 16 && badUsageFrac == 0, "ucurr_getDefaultFractionDigitsForUsage invalid usage");
    status = 0;
    const double roundInc = ucurr_getRoundingIncrement_nid_postfix(u"TRY", &status);
    Require((status <= 0 || status == 2) && roundInc >= 0.0, "ucurr_getRoundingIncrement failed");
    status = 0;
    const double roundUsage = ucurr_getRoundingIncrementForUsage_nid_postfix(u"TRY", 0, &status);
    Require((status <= 0 || status == 2) && roundUsage >= 0.0, "ucurr_getRoundingIncrementForUsage failed");

    static_cast<void>(ucurr_getNumericCode_nid_postfix(u"TRY"));
    status = 0;
    std::int8_t isChoice = 0;
    std::int32_t nameLen = 0;
    const char16_t* name = ucurr_getName(u"TRY", "en_US", 0, &isChoice, &nameLen, &status);
    Require((status <= 0 || status == 2) && name != nullptr && nameLen == 3, "ucurr_getName failed");
    status = 0;
    const char16_t* pluralName = ucurr_getPluralName_nid_postfix(u"TRY", "en_US", &isChoice, "other", &nameLen, &status);
    Require((status <= 0 || status == 2) && pluralName != nullptr && nameLen == 3, "ucurr_getPluralName failed");

    status = 0;
    static_cast<void>(ucurr_countCurrencies_nid_postfix("tr_TR", 1700000000000.0, &status));
    status = 0;
    static_cast<void>(ucurr_forLocaleAndDate_nid_postfix("tr_TR", 1700000000000.0, 1, code, 8, &status));
    status = 0;
    static_cast<void>(ucurr_isAvailable_nid_postfix(u"TRY", 0.0, 1700000000000.0, &status));

    status = 0;
    UEnumeration* isoEnum = ucurr_openISOCurrencies(1u, &status);
    if (isoEnum) uenum_close_nid_postfix(isoEnum);
    status = 0;
    UEnumeration* kwEnum = ucurr_getKeywordValuesForLocale_nid_postfix("currency", "tr_TR", 1, &status);
    if (kwEnum) uenum_close_nid_postfix(kwEnum);

    status = 0;
    Require(ucurr_unregister_nid_postfix(regKey, &status) != 0 && status == 0, "ucurr_unregister failed");
}

}

int main() {
    try {
        ApplicationHeapInitialize_nid_no_patch(ApplicationEmptyProcessParameters_nid_no_patch());
        TestLocaleAndCleanup();
        TestCurrency();
        LibcRunShutdown_nid_postfix();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        try { LibcRunShutdown_nid_postfix(); }
        catch (...) {}
        return 1;
    }
}
