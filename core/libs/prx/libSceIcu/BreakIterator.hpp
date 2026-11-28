#pragma once
#include "prx/libc/include/general/VabiMacros.hpp"
#include <cstdint>

struct UBreakIterator;
struct UParseError;
struct UText;

extern "C" {

UBreakIterator* APS5_VABI ubrk_open(std::int32_t type, const char* locale, const char16_t* text,
                                    std::int32_t textLength, std::int32_t* status);
void APS5_VABI ubrk_close(UBreakIterator* bi);
void APS5_VABI ubrk_setText(UBreakIterator* bi, const char16_t* text, std::int32_t textLength, std::int32_t* status);
void APS5_VABI ubrk_setUText(UBreakIterator* bi, UText* text, std::int32_t* status);
std::int32_t APS5_VABI ubrk_current(const UBreakIterator* bi);
std::int32_t APS5_VABI ubrk_next(UBreakIterator* bi);
std::int32_t APS5_VABI ubrk_previous(UBreakIterator* bi);
std::int32_t APS5_VABI ubrk_first(UBreakIterator* bi);
std::int32_t APS5_VABI ubrk_last(UBreakIterator* bi);
std::int32_t APS5_VABI ubrk_preceding(UBreakIterator* bi, std::int32_t offset);
std::int32_t APS5_VABI ubrk_following(UBreakIterator* bi, std::int32_t offset);
const char* APS5_VABI ubrk_getAvailable(std::int32_t index);
std::int32_t APS5_VABI ubrk_countAvailable();
std::int8_t APS5_VABI ubrk_isBoundary(UBreakIterator* bi, std::int32_t offset);
std::int32_t APS5_VABI ubrk_getRuleStatus(UBreakIterator* bi);
std::int32_t APS5_VABI ubrk_getRuleStatusVec_nid_postfix(UBreakIterator* bi, std::int32_t* fillInVec,
                                                         std::int32_t capacity, std::int32_t* status);
const char* APS5_VABI ubrk_getLocaleByType_nid_postfix(const UBreakIterator* bi, std::int32_t type,
                                                       std::int32_t* status);
UBreakIterator* APS5_VABI ubrk_openRules_nid_postfix(const char16_t* rules, std::int32_t rulesLength,
                                                     const char16_t* text, std::int32_t textLength,
                                                     UParseError* parseErr, std::int32_t* status);
UBreakIterator* APS5_VABI ubrk_openBinaryRules_nid_postfix(const std::uint8_t* binaryRules, std::int32_t rulesLength,
                                                           const char16_t* text, std::int32_t textLength,
                                                           std::int32_t* status);
std::int32_t APS5_VABI ubrk_getBinaryRules_nid_postfix(UBreakIterator* bi, std::uint8_t* binaryRules,
                                                       std::int32_t rulesCapacity, std::int32_t* status);
UBreakIterator* APS5_VABI ubrk_safeClone_nid_postfix(const UBreakIterator* bi, void* stackBuffer,
                                                     std::int32_t* pBufferSize, std::int32_t* status);
void APS5_VABI ubrk_refreshUText_nid_postfix(UBreakIterator* bi, UText* text, std::int32_t* status);
std::int32_t APS5_VABI u_strToTitle_nid_postfix(char16_t* dest, std::int32_t destCapacity, const char16_t* src,
                                                std::int32_t srcLength, UBreakIterator* titleIter, const char* locale,
                                                std::int32_t* pErrorCode);

}
