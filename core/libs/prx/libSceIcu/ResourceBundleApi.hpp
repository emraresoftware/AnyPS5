#pragma once
#include "prx/libc/include/general/VabiMacros.hpp"
#include <cstdint>

struct UEnumeration;
struct UResourceBundle;

extern "C" {
UResourceBundle* APS5_VABI ures_open(const char* packageName, const char* locale, std::int32_t* status);
UResourceBundle* APS5_VABI ures_openDirect_nid_postfix(const char* packageName, const char* locale, std::int32_t* status);
UResourceBundle* APS5_VABI ures_openNoDefault_nid_postfix(const char* path, const char* localeID, std::int32_t* status);
void APS5_VABI ures_openFillIn_nid_postfix(UResourceBundle* r, const char* packageName, const char* localeID,
                                           std::int32_t* status);
void APS5_VABI ures_openDirectFillIn_nid_postfix(UResourceBundle* r, const char* packageName, const char* locale,
                                                 std::int32_t* status);
UResourceBundle* APS5_VABI ures_getByKey(const UResourceBundle* resourceBundle, const char* key, UResourceBundle* fillIn,
                                         std::int32_t* status);
UResourceBundle* APS5_VABI ures_getByKeyWithFallback_nid_postfix(const UResourceBundle* resB, const char* inKey,
                                                                 UResourceBundle* fillIn, std::int32_t* status);
UResourceBundle* APS5_VABI ures_getByIndex_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t indexR,
                                                       UResourceBundle* fillIn, std::int32_t* status);
const char16_t* APS5_VABI ures_getStringByKey(const UResourceBundle* resB, const char* key, std::int32_t* len,
                                              std::int32_t* status);
const char16_t* APS5_VABI ures_getStringByKeyWithFallback_nid_postfix(const UResourceBundle* resB, const char* inKey,
                                                                      std::int32_t* len, std::int32_t* status);
const char16_t* APS5_VABI ures_getStringByIndex_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t indexS,
                                                            std::int32_t* len, std::int32_t* status);
const char16_t* APS5_VABI ures_getString_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t* len,
                                                     std::int32_t* status);
UResourceBundle* APS5_VABI ures_getNextResource_nid_postfix(UResourceBundle* resourceBundle, UResourceBundle* fillIn,
                                                            std::int32_t* status);
const char16_t* APS5_VABI ures_getNextString_nid_postfix(UResourceBundle* resourceBundle, std::int32_t* len,
                                                         const char** key, std::int32_t* status);
void APS5_VABI ures_resetIterator_nid_postfix(UResourceBundle* resourceBundle);
const char* APS5_VABI ures_getKey_nid_postfix(const UResourceBundle* resourceBundle);
std::int32_t APS5_VABI ures_getType_nid_postfix(const UResourceBundle* resourceBundle);
std::int32_t APS5_VABI ures_getSize_nid_postfix(const UResourceBundle* resourceBundle);
std::int32_t APS5_VABI ures_getInt_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t* status);
const std::int32_t* APS5_VABI ures_getIntVector_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t* len,
                                                            std::int32_t* status);
const std::uint8_t* APS5_VABI ures_getBinary_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t* len,
                                                         std::int32_t* status);
void APS5_VABI ures_getVersion_nid_postfix(const UResourceBundle* resB, std::uint8_t* versionInfo);
const char* APS5_VABI ures_getVersionNumber_nid_postfix(const UResourceBundle* resourceBundle);
const char* APS5_VABI ures_getVersionNumberInternal_nid_postfix(const UResourceBundle* resourceBundle);
void APS5_VABI ures_getVersionByKey_nid_postfix(const UResourceBundle* resB, const char* key, std::uint8_t* ver,
                                                std::int32_t* status);
const char* APS5_VABI ures_getLocaleByType_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t type,
                                                       std::int32_t* status);
UEnumeration* APS5_VABI ures_getKeywordValues_nid_postfix(const char* path, const char* keyword, std::int32_t* status);
UResourceBundle* APS5_VABI ures_findResource_nid_postfix(const char* pathToResource, UResourceBundle* fillIn,
                                                         std::int32_t* status);
UResourceBundle* APS5_VABI ures_findSubResource_nid_postfix(const UResourceBundle* resB, char* pathToResource,
                                                            UResourceBundle* fillIn, std::int32_t* status);
void APS5_VABI udata_setAppData_nid_postfix(const char* packageName, const void* data, std::int32_t* err);
void APS5_VABI res_read_nid_postfix(void* pResData, const void* pInfo, const void* inBytes, std::int32_t length,
                                    std::int32_t* errorCode);
std::int32_t APS5_VABI res_countArrayItems_nid_postfix(const void* pResData, std::uint32_t res);
const char16_t* APS5_VABI res_getAlias_nid_postfix(const void* pResData, std::uint32_t res, std::int32_t* pLength);
std::uint32_t APS5_VABI res_getArrayItem_nid_postfix(const void* pResData, std::uint32_t array, std::int32_t indexS);
const std::uint8_t* APS5_VABI res_getBinaryNoTrace_nid_postfix(const void* pResData, std::uint32_t res,
                                                               std::int32_t* pLength);
const std::int32_t* APS5_VABI res_getIntVectorNoTrace_nid_postfix(const void* pResData, std::uint32_t res,
                                                                  std::int32_t* pLength);
std::uint32_t APS5_VABI res_getResource_nid_postfix(const void* pResData, const char* key);
const char16_t* APS5_VABI res_getStringNoTrace_nid_postfix(const void* pResData, std::uint32_t res,
                                                           std::int32_t* pLength);
std::uint32_t APS5_VABI res_getTableItemByIndex_nid_postfix(const void* pResData, std::uint32_t table,
                                                            std::int32_t indexS, const char** key);
std::uint32_t APS5_VABI res_getTableItemByKey_nid_postfix(const void* pResData, std::uint32_t table,
                                                          std::int32_t* indexS, const char** key);
}
