#include "prx/libSceIcu/HostEnumeration.hpp"
#include "prx/libc/include/General.hpp"
#include "unicode/udata.h"
#include "unicode/ures.h"
#include "uresdata.h"
#include "uresimp.h"
#include <cstdint>
#include <mutex>
#include <stdexcept>
#include <unordered_set>

namespace {

static_assert(sizeof(UResourceBundle) <= 200);

constexpr auto HostUresOpen = &ures_open;
constexpr auto HostUresOpenDirect = &ures_openDirect;
constexpr auto HostUresOpenNoDefault = &ures_openNoDefault;
constexpr auto HostUresOpenFillIn = &ures_openFillIn;
constexpr auto HostUresOpenDirectFillIn = &ures_openDirectFillIn;
constexpr auto HostUresClose = &ures_close;
constexpr auto HostUresGetByKey = &ures_getByKey;
constexpr auto HostUresGetByKeyWithFallback = &ures_getByKeyWithFallback;
constexpr auto HostUresGetByIndex = &ures_getByIndex;
constexpr auto HostUresGetStringByKey = &ures_getStringByKey;
constexpr auto HostUresGetStringByKeyWithFallback = &ures_getStringByKeyWithFallback;
constexpr auto HostUresGetStringByIndex = &ures_getStringByIndex;
constexpr auto HostUresGetString = &ures_getString;
constexpr auto HostUresGetNextResource = &ures_getNextResource;
constexpr auto HostUresGetNextString = &ures_getNextString;
constexpr auto HostUresResetIterator = &ures_resetIterator;
constexpr auto HostUresGetKey = &ures_getKey;
constexpr auto HostUresGetType = &ures_getType;
constexpr auto HostUresGetSize = &ures_getSize;
constexpr auto HostUresGetInt = &ures_getInt;
constexpr auto HostUresGetIntVector = &ures_getIntVector;
constexpr auto HostUresGetBinary = &ures_getBinary;
constexpr auto HostUresGetVersion = &ures_getVersion;
constexpr auto HostUresGetVersionNumber = &ures_getVersionNumber;
constexpr auto HostUresGetVersionNumberInternal = &ures_getVersionNumberInternal;
constexpr auto HostUresGetVersionByKey = &ures_getVersionByKey;
constexpr auto HostUresGetLocaleByType = &ures_getLocaleByType;
constexpr auto HostUresGetKeywordValues = &ures_getKeywordValues;
constexpr auto HostUresFindResource = &ures_findResource;
constexpr auto HostUresFindSubResource = &ures_findSubResource;
constexpr auto HostUdataSetAppData = &udata_setAppData;
constexpr auto HostResRead = &res_read;
constexpr auto HostResCountArrayItems = &res_countArrayItems;
constexpr auto HostResGetAlias = &res_getAlias;
constexpr auto HostResGetArrayItem = &res_getArrayItem;
constexpr auto HostResGetBinaryNoTrace = &res_getBinaryNoTrace;
constexpr auto HostResGetIntVectorNoTrace = &res_getIntVectorNoTrace;
constexpr auto HostResGetResource = &res_getResource;
constexpr auto HostResGetStringNoTrace = &res_getStringNoTrace;
constexpr auto HostResGetTableItemByIndex = &res_getTableItemByIndex;
constexpr auto HostResGetTableItemByKey = &res_getTableItemByKey;

std::mutex g_bundleMutex;
std::unordered_set<UResourceBundle*> g_hostBundles;

void TrackHostBundle(UResourceBundle* bundle) {
    if (!bundle) return;
    std::lock_guard lock(g_bundleMutex);
    g_hostBundles.insert(bundle);
}

bool UntrackHostBundle(UResourceBundle* bundle) {
    std::lock_guard lock(g_bundleMutex);
    return g_hostBundles.erase(bundle) != 0;
}

}

#undef ures_open
#undef ures_close
#undef ures_getByKey
#undef ures_getStringByKey

#include "prx/libSceIcu/RecoveredSignatures.hpp"
#include "prx/libSceIcu/ResourceBundleApi.hpp"

extern "C" {

void APS5_VABI ures_close(UResourceBundle* resB) {
    if (!resB) return;
    if (UntrackHostBundle(resB)) {
        HostUresClose(resB);
        return;
    }
    throw std::runtime_error("ures_close: untracked UResourceBundle handle");
}

UResourceBundle* APS5_VABI ures_open(const char* packageName, const char* locale, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* bundle = HostUresOpen(packageName, locale, reinterpret_cast<UErrorCode*>(status));
    if (bundle && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(bundle);
    return bundle;
}

UResourceBundle* APS5_VABI ures_openDirect_nid_postfix(const char* packageName, const char* locale,
                                                       std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* bundle = HostUresOpenDirect(packageName, locale, reinterpret_cast<UErrorCode*>(status));
    if (bundle && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(bundle);
    return bundle;
}

UResourceBundle* APS5_VABI ures_openNoDefault_nid_postfix(const char* path, const char* localeID,
                                                          std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* bundle = HostUresOpenNoDefault(path, localeID, reinterpret_cast<UErrorCode*>(status));
    if (bundle && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(bundle);
    return bundle;
}

void APS5_VABI ures_openFillIn_nid_postfix(UResourceBundle* r, const char* packageName, const char* localeID,
                                           std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    HostUresOpenFillIn(r, packageName, localeID, reinterpret_cast<UErrorCode*>(status));
    if (r && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(r);
}

void APS5_VABI ures_openDirectFillIn_nid_postfix(UResourceBundle* r, const char* packageName, const char* locale,
                                                 std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    HostUresOpenDirectFillIn(r, packageName, locale, reinterpret_cast<UErrorCode*>(status));
    if (r && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(r);
}

UResourceBundle* APS5_VABI ures_getByKey(const UResourceBundle* resourceBundle, const char* key,
                                         UResourceBundle* fillIn, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* result = HostUresGetByKey(resourceBundle, key, fillIn, reinterpret_cast<UErrorCode*>(status));
    if (result && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(result);
    return result;
}

UResourceBundle* APS5_VABI ures_getByKeyWithFallback_nid_postfix(const UResourceBundle* resB, const char* inKey,
                                                                 UResourceBundle* fillIn, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* result =
        HostUresGetByKeyWithFallback(resB, inKey, fillIn, reinterpret_cast<UErrorCode*>(status));
    if (result && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(result);
    return result;
}

UResourceBundle* APS5_VABI ures_getByIndex_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t indexR,
                                                       UResourceBundle* fillIn, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* result = HostUresGetByIndex(resourceBundle, indexR, fillIn, reinterpret_cast<UErrorCode*>(status));
    if (result && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(result);
    return result;
}

const char16_t* APS5_VABI ures_getStringByKey(const UResourceBundle* resB, const char* key, std::int32_t* len,
                                              std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetStringByKey(resB, key, len, reinterpret_cast<UErrorCode*>(status));
}

const char16_t* APS5_VABI ures_getStringByKeyWithFallback_nid_postfix(const UResourceBundle* resB, const char* inKey,
                                                                      std::int32_t* len, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetStringByKeyWithFallback(resB, inKey, len, reinterpret_cast<UErrorCode*>(status));
}

const char16_t* APS5_VABI ures_getStringByIndex_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t indexS,
                                                            std::int32_t* len, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetStringByIndex(resourceBundle, indexS, len, reinterpret_cast<UErrorCode*>(status));
}

const char16_t* APS5_VABI ures_getString_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t* len,
                                                     std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetString(resourceBundle, len, reinterpret_cast<UErrorCode*>(status));
}

UResourceBundle* APS5_VABI ures_getNextResource_nid_postfix(UResourceBundle* resourceBundle, UResourceBundle* fillIn,
                                                            std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* result = HostUresGetNextResource(resourceBundle, fillIn, reinterpret_cast<UErrorCode*>(status));
    if (result && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(result);
    return result;
}

const char16_t* APS5_VABI ures_getNextString_nid_postfix(UResourceBundle* resourceBundle, std::int32_t* len,
                                                         const char** key, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetNextString(resourceBundle, len, key, reinterpret_cast<UErrorCode*>(status));
}

void APS5_VABI ures_resetIterator_nid_postfix(UResourceBundle* resourceBundle) {
    HostUresResetIterator(resourceBundle);
}

const char* APS5_VABI ures_getKey_nid_postfix(const UResourceBundle* resourceBundle) {
    return HostUresGetKey(resourceBundle);
}

std::int32_t APS5_VABI ures_getType_nid_postfix(const UResourceBundle* resourceBundle) {
    return static_cast<std::int32_t>(HostUresGetType(resourceBundle));
}

std::int32_t APS5_VABI ures_getSize_nid_postfix(const UResourceBundle* resourceBundle) {
    return HostUresGetSize(resourceBundle);
}

std::int32_t APS5_VABI ures_getInt_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetInt(resourceBundle, reinterpret_cast<UErrorCode*>(status));
}

const std::int32_t* APS5_VABI ures_getIntVector_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t* len,
                                                            std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetIntVector(resourceBundle, len, reinterpret_cast<UErrorCode*>(status));
}

const std::uint8_t* APS5_VABI ures_getBinary_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t* len,
                                                         std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetBinary(resourceBundle, len, reinterpret_cast<UErrorCode*>(status));
}

void APS5_VABI ures_getVersion_nid_postfix(const UResourceBundle* resB, std::uint8_t* versionInfo) {
    HostUresGetVersion(resB, versionInfo);
}

const char* APS5_VABI ures_getVersionNumber_nid_postfix(const UResourceBundle* resourceBundle) {
    return HostUresGetVersionNumber(resourceBundle);
}

const char* APS5_VABI ures_getVersionNumberInternal_nid_postfix(const UResourceBundle* resourceBundle) {
    return HostUresGetVersionNumberInternal(resourceBundle);
}

void APS5_VABI ures_getVersionByKey_nid_postfix(const UResourceBundle* resB, const char* key, std::uint8_t* ver,
                                                std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    HostUresGetVersionByKey(resB, key, ver, reinterpret_cast<UErrorCode*>(status));
}

const char* APS5_VABI ures_getLocaleByType_nid_postfix(const UResourceBundle* resourceBundle, std::int32_t type,
                                                       std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    return HostUresGetLocaleByType(resourceBundle, static_cast<ULocDataLocaleType>(type),
                                   reinterpret_cast<UErrorCode*>(status));
}

UEnumeration* APS5_VABI ures_getKeywordValues_nid_postfix(const char* path, const char* keyword, std::int32_t* status) {
    return Icu::OpenHostEnumeration(
        status,
        [path, keyword](UErrorCode* local) -> UEnumeration* { return HostUresGetKeywordValues(path, keyword, local); },
        __func__);
}

UResourceBundle* APS5_VABI ures_findResource_nid_postfix(const char* pathToResource, UResourceBundle* fillIn,
                                                         std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* result = HostUresFindResource(pathToResource, fillIn, reinterpret_cast<UErrorCode*>(status));
    if (result && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(result);
    return result;
}

UResourceBundle* APS5_VABI ures_findSubResource_nid_postfix(const UResourceBundle* resB, char* pathToResource,
                                                            UResourceBundle* fillIn, std::int32_t* status) {
    if (!status) APS5_INVALID_ARG_EX;
    UResourceBundle* result =
        HostUresFindSubResource(resB, pathToResource, fillIn, reinterpret_cast<UErrorCode*>(status));
    if (result && U_SUCCESS(*reinterpret_cast<UErrorCode*>(status))) TrackHostBundle(result);
    return result;
}

void APS5_VABI udata_setAppData_nid_postfix(const char* packageName, const void* data, std::int32_t* err) {
    if (!err) APS5_INVALID_ARG_EX;
    HostUdataSetAppData(packageName, data, reinterpret_cast<UErrorCode*>(err));
}

void APS5_VABI res_read_nid_postfix(void* pResData, const void* pInfo, const void* inBytes, std::int32_t length,
                                    std::int32_t* errorCode) {
    if (!errorCode) APS5_INVALID_ARG_EX;
    HostResRead(static_cast<ResourceData*>(pResData), static_cast<const UDataInfo*>(pInfo), inBytes, length,
                reinterpret_cast<UErrorCode*>(errorCode));
}

std::int32_t APS5_VABI res_countArrayItems_nid_postfix(const void* pResData, std::uint32_t res) {
    return HostResCountArrayItems(static_cast<const ResourceData*>(pResData), static_cast<Resource>(res));
}

const char16_t* APS5_VABI res_getAlias_nid_postfix(const void* pResData, std::uint32_t res, std::int32_t* pLength) {
    return HostResGetAlias(static_cast<const ResourceData*>(pResData), static_cast<Resource>(res), pLength);
}

std::uint32_t APS5_VABI res_getArrayItem_nid_postfix(const void* pResData, std::uint32_t array, std::int32_t indexS) {
    return static_cast<std::uint32_t>(
        HostResGetArrayItem(static_cast<const ResourceData*>(pResData), static_cast<Resource>(array), indexS));
}

const std::uint8_t* APS5_VABI res_getBinaryNoTrace_nid_postfix(const void* pResData, std::uint32_t res,
                                                               std::int32_t* pLength) {
    return HostResGetBinaryNoTrace(static_cast<const ResourceData*>(pResData), static_cast<Resource>(res), pLength);
}

const std::int32_t* APS5_VABI res_getIntVectorNoTrace_nid_postfix(const void* pResData, std::uint32_t res,
                                                                  std::int32_t* pLength) {
    return HostResGetIntVectorNoTrace(static_cast<const ResourceData*>(pResData), static_cast<Resource>(res), pLength);
}

std::uint32_t APS5_VABI res_getResource_nid_postfix(const void* pResData, const char* key) {
    return static_cast<std::uint32_t>(HostResGetResource(static_cast<const ResourceData*>(pResData), key));
}

const char16_t* APS5_VABI res_getStringNoTrace_nid_postfix(const void* pResData, std::uint32_t res,
                                                           std::int32_t* pLength) {
    return HostResGetStringNoTrace(static_cast<const ResourceData*>(pResData), static_cast<Resource>(res), pLength);
}

std::uint32_t APS5_VABI res_getTableItemByIndex_nid_postfix(const void* pResData, std::uint32_t table,
                                                            std::int32_t indexS, const char** key) {
    return static_cast<std::uint32_t>(HostResGetTableItemByIndex(static_cast<const ResourceData*>(pResData),
                                                                 static_cast<Resource>(table), indexS, key));
}

std::uint32_t APS5_VABI res_getTableItemByKey_nid_postfix(const void* pResData, std::uint32_t table,
                                                          std::int32_t* indexS, const char** key) {
    return static_cast<std::uint32_t>(HostResGetTableItemByKey(static_cast<const ResourceData*>(pResData),
                                                               static_cast<Resource>(table), indexS, key));
}

}
