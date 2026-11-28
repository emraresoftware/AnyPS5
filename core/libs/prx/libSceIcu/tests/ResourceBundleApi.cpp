#include "prx/libSceIcu/libSceIcu.hpp"
#include "prx/libc/include/ApplicationHeap.hpp"
#include "prx/libc/include/Shutdown.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

struct DataInfoHeader {
    std::uint16_t size;
    std::uint16_t reservedWord;
    std::uint8_t isBigEndian;
    std::uint8_t charsetFamily;
    std::uint8_t sizeofUChar;
    std::uint8_t reservedByte;
    std::uint8_t dataFormat[4];
    std::uint8_t formatVersion[4];
    std::uint8_t dataVersion[4];
};

struct MappedHeader {
    std::uint16_t headerSize;
    std::uint8_t magic1;
    std::uint8_t magic2;
    DataInfoHeader info;
    std::uint8_t pad[8];
};

static_assert(sizeof(MappedHeader) == 32);

struct ResBuilder {
    std::vector<std::uint8_t> bytes;

    ResBuilder() {
        bytes.resize(4, 0);
    }

    void Align4() {
        while ((bytes.size() & 3u) != 0) bytes.push_back(0);
    }

    void PushU16(std::uint16_t value) {
        bytes.push_back(static_cast<std::uint8_t>(value & 0xffu));
        bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xffu));
    }

    void PushU32(std::uint32_t value) {
        bytes.push_back(static_cast<std::uint8_t>(value & 0xffu));
        bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xffu));
        bytes.push_back(static_cast<std::uint8_t>((value >> 16) & 0xffu));
        bytes.push_back(static_cast<std::uint8_t>((value >> 24) & 0xffu));
    }

    std::uint16_t AddKey(const char* key) {
        const auto offset = static_cast<std::uint16_t>(bytes.size());
        for (const char* p = key; *p; ++p) bytes.push_back(static_cast<std::uint8_t>(*p));
        bytes.push_back(0);
        return offset;
    }

    std::uint32_t AddString(std::uint32_t typeTag, const std::u16string& text) {
        Align4();
        const auto wordOffset = static_cast<std::uint32_t>(bytes.size() / 4);
        PushU32(static_cast<std::uint32_t>(text.size()));
        for (char16_t ch : text) PushU16(static_cast<std::uint16_t>(ch));
        PushU16(0);
        Align4();
        return (typeTag << 28) | wordOffset;
    }

    std::uint32_t AddBinary(const std::vector<std::uint8_t>& payload) {
        Align4();
        const auto wordOffset = static_cast<std::uint32_t>(bytes.size() / 4);
        PushU32(static_cast<std::uint32_t>(payload.size()));
        bytes.insert(bytes.end(), payload.begin(), payload.end());
        Align4();
        return (1u << 28) | wordOffset;
    }

    std::uint32_t AddIntVector(const std::vector<std::int32_t>& values) {
        Align4();
        const auto wordOffset = static_cast<std::uint32_t>(bytes.size() / 4);
        PushU32(static_cast<std::uint32_t>(values.size()));
        for (std::int32_t v : values) PushU32(static_cast<std::uint32_t>(v));
        return (14u << 28) | wordOffset;
    }

    std::uint32_t AddArray(const std::vector<std::uint32_t>& items) {
        Align4();
        const auto wordOffset = static_cast<std::uint32_t>(bytes.size() / 4);
        PushU32(static_cast<std::uint32_t>(items.size()));
        for (std::uint32_t item : items) PushU32(item);
        return (8u << 28) | wordOffset;
    }

    std::uint32_t AddTable(const std::vector<std::pair<std::uint16_t, std::uint32_t>>& entries) {
        Align4();
        const auto wordOffset = static_cast<std::uint32_t>(bytes.size() / 4);
        PushU16(static_cast<std::uint16_t>(entries.size()));
        for (const auto& [keyOffset, res] : entries) {
            static_cast<void>(res);
            PushU16(keyOffset);
        }
        Align4();
        for (const auto& [keyOffset, res] : entries) {
            static_cast<void>(keyOffset);
            PushU32(res);
        }
        return (2u << 28) | wordOffset;
    }

    void SetRoot(std::uint32_t rootRes) {
        std::memcpy(bytes.data(), &rootRes, sizeof(rootRes));
    }
};

std::vector<std::uint8_t> BuildResPayload() {
    ResBuilder b;
    const auto kVersion = b.AddKey("Version");
    const auto kAlias = b.AddKey("alias");
    const auto kArr = b.AddKey("arr");
    const auto kBin = b.AddKey("bin");
    const auto kGreeting = b.AddKey("greeting");
    const auto kIvec = b.AddKey("ivec");
    const auto kNum = b.AddKey("num");
    const auto kSub = b.AddKey("sub");
    const auto kLeaf = b.AddKey("leaf");

    const auto rVersion = b.AddString(0u, u"2.3");
    const auto rAlias = b.AddString(3u, u"/testpkg/root/greeting");
    const auto rArr0 = b.AddString(0u, u"one");
    const auto rArr1 = b.AddString(0u, u"two");
    const auto rArr = b.AddArray({rArr0, rArr1});
    const auto rBin = b.AddBinary({0xde, 0xad, 0xbe, 0xef});
    const auto rGreeting = b.AddString(0u, u"HelloPS5");
    const auto rIvec = b.AddIntVector({10, -20, 300});
    const auto rNum = (7u << 28) | (42u & 0x0fffffffu);
    const auto rLeaf = b.AddString(0u, u"NestedVal");
    const auto rSub = b.AddTable({{kLeaf, rLeaf}});
    const auto root = b.AddTable({
        {kVersion, rVersion},
        {kAlias, rAlias},
        {kArr, rArr},
        {kBin, rBin},
        {kGreeting, rGreeting},
        {kIvec, rIvec},
        {kNum, rNum},
        {kSub, rSub},
    });
    b.SetRoot(root);
    return b.bytes;
}

std::vector<std::uint8_t> BuildPackageBlob(const std::vector<std::uint8_t>& resPayload) {
    MappedHeader resHeader{};
    resHeader.headerSize = sizeof(MappedHeader);
    resHeader.magic1 = 0xda;
    resHeader.magic2 = 0x27;
    resHeader.info.size = sizeof(DataInfoHeader);
    resHeader.info.sizeofUChar = 2;
    resHeader.info.dataFormat[0] = 'R';
    resHeader.info.dataFormat[1] = 'e';
    resHeader.info.dataFormat[2] = 's';
    resHeader.info.dataFormat[3] = 'B';
    resHeader.info.formatVersion[0] = 1;
    resHeader.info.dataVersion[0] = 2;
    resHeader.info.dataVersion[1] = 3;

    MappedHeader cmnHeader{};
    cmnHeader.headerSize = sizeof(MappedHeader);
    cmnHeader.magic1 = 0xda;
    cmnHeader.magic2 = 0x27;
    cmnHeader.info.size = sizeof(DataInfoHeader);
    cmnHeader.info.sizeofUChar = 2;
    cmnHeader.info.dataFormat[0] = 'C';
    cmnHeader.info.dataFormat[1] = 'm';
    cmnHeader.info.dataFormat[2] = 'n';
    cmnHeader.info.dataFormat[3] = 'D';
    cmnHeader.info.formatVersion[0] = 1;

    const std::string entryName = "testpkg/root.res";
    const std::uint32_t tocSize = 4 + 8;
    const std::uint32_t nameOffset = tocSize;
    std::uint32_t dataOffset = nameOffset + static_cast<std::uint32_t>(entryName.size()) + 1u;
    dataOffset = (dataOffset + 15u) & ~15u;

    std::vector<std::uint8_t> pkg(sizeof(MappedHeader) + dataOffset + sizeof(MappedHeader) + resPayload.size(), 0);
    std::memcpy(pkg.data(), &cmnHeader, sizeof(cmnHeader));
    std::uint8_t* toc = pkg.data() + sizeof(MappedHeader);
    const std::uint32_t count = 1;
    std::memcpy(toc, &count, 4);
    std::memcpy(toc + 4, &nameOffset, 4);
    std::memcpy(toc + 8, &dataOffset, 4);
    std::memcpy(toc + nameOffset, entryName.c_str(), entryName.size() + 1);
    std::memcpy(toc + dataOffset, &resHeader, sizeof(resHeader));
    std::memcpy(toc + dataOffset + sizeof(resHeader), resPayload.data(), resPayload.size());
    return pkg;
}

void TestLowLevelResApi(const std::vector<std::uint8_t>& payload) {
    DataInfoHeader info{};
    info.size = sizeof(DataInfoHeader);
    info.sizeofUChar = 2;
    info.dataFormat[0] = 'R';
    info.dataFormat[1] = 'e';
    info.dataFormat[2] = 's';
    info.dataFormat[3] = 'B';
    info.formatVersion[0] = 1;
    info.dataVersion[0] = 2;
    info.dataVersion[1] = 3;

    alignas(16) std::uint8_t resData[256]{};
    std::int32_t status = 0;
    res_read_nid_postfix(resData, &info, payload.data(), static_cast<std::int32_t>(payload.size()), &status);
    Require(status == 0, "res_read failed");

    const std::uint32_t rGreeting = res_getResource_nid_postfix(resData, "greeting");
    std::int32_t strLen = 0;
    const char16_t* greeting = res_getStringNoTrace_nid_postfix(resData, rGreeting, &strLen);
    Require(greeting != nullptr && strLen == 8 && greeting[0] == u'H' && greeting[7] == u'5', "res_getStringNoTrace mismatch");

    const std::uint32_t rAlias = res_getResource_nid_postfix(resData, "alias");
    std::int32_t aliasLen = 0;
    const char16_t* alias = res_getAlias_nid_postfix(resData, rAlias, &aliasLen);
    Require(alias != nullptr && aliasLen > 5 && alias[0] == u'/', "res_getAlias mismatch");

    const std::uint32_t rArr = res_getResource_nid_postfix(resData, "arr");
    Require(res_countArrayItems_nid_postfix(resData, rArr) == 2, "res_countArrayItems mismatch");
    const std::uint32_t rArr1 = res_getArrayItem_nid_postfix(resData, rArr, 1);
    std::int32_t itemLen = 0;
    const char16_t* item1 = res_getStringNoTrace_nid_postfix(resData, rArr1, &itemLen);
    Require(item1 != nullptr && itemLen == 3 && item1[0] == u't', "res_getArrayItem mismatch");

    const std::uint32_t rBin = res_getResource_nid_postfix(resData, "bin");
    std::int32_t binLen = 0;
    const std::uint8_t* bin = res_getBinaryNoTrace_nid_postfix(resData, rBin, &binLen);
    Require(bin != nullptr && binLen == 4 && bin[0] == 0xde && bin[3] == 0xef, "res_getBinaryNoTrace mismatch");

    const std::uint32_t rIvec = res_getResource_nid_postfix(resData, "ivec");
    std::int32_t ivecLen = 0;
    const std::int32_t* ivec = res_getIntVectorNoTrace_nid_postfix(resData, rIvec, &ivecLen);
    Require(ivec != nullptr && ivecLen == 3 && ivec[0] == 10 && ivec[1] == -20 && ivec[2] == 300, "res_getIntVectorNoTrace mismatch");

    const std::uint32_t rSub = res_getResource_nid_postfix(resData, "sub");
    const char* key = nullptr;
    const std::uint32_t byIdx = res_getTableItemByIndex_nid_postfix(resData, rSub, 0, &key);
    Require(key != nullptr && std::strcmp(key, "leaf") == 0, "res_getTableItemByIndex mismatch");
    std::int32_t idxOut = -1;
    const char* lookupKey = "leaf";
    const std::uint32_t byKey = res_getTableItemByKey_nid_postfix(resData, rSub, &idxOut, &lookupKey);
    Require(byKey == byIdx && idxOut == 0, "res_getTableItemByKey mismatch");
}

void TestHighLevelUresApi(const std::vector<std::uint8_t>& pkg) {
    std::int32_t status = 0;
    udata_setAppData_nid_postfix("testpkg", pkg.data(), &status);
    Require(status == 0, "udata_setAppData failed");

    UResourceBundle* root = ures_open("testpkg", "root", &status);
    Require(status <= 0 && root != nullptr, "ures_open failed");
    Require(ures_getType_nid_postfix(root) == 2, "root type mismatch");
    Require(ures_getSize_nid_postfix(root) == 8, "root size mismatch");
    const char* verNum = ures_getVersionNumber_nid_postfix(root);
    const char* verInt = ures_getVersionNumberInternal_nid_postfix(root);
    Require(verNum != nullptr && verInt != nullptr && std::strcmp(verNum, verInt) == 0, "version string mismatch");
    std::uint8_t verInfo[4]{};
    ures_getVersion_nid_postfix(root, verInfo);
    Require(verInfo[0] == 2 && verInfo[1] == 3, "ures_getVersion mismatch");
    const char* loc = ures_getLocaleByType_nid_postfix(root, 0, &status);
    Require(status == 0 && loc != nullptr, "ures_getLocaleByType failed");

    std::int32_t len = 0;
    const char16_t* greet = ures_getStringByKey(root, "greeting", &len, &status);
    Require(status == 0 && greet != nullptr && len == 8 && greet[0] == u'H', "ures_getStringByKey failed");

    const char16_t* greetFb = ures_getStringByKeyWithFallback_nid_postfix(root, "greeting", &len, &status);
    Require(status == 0 && greetFb != nullptr && len == 8, "ures_getStringByKeyWithFallback failed");

    UResourceBundle* numRes = ures_getByKey(root, "num", nullptr, &status);
    Require(status == 0 && numRes != nullptr && ures_getInt_nid_postfix(numRes, &status) == 42 && status == 0,
            "ures_getByKey/ures_getInt failed");
    Require(std::strcmp(ures_getKey_nid_postfix(numRes), "num") == 0, "ures_getKey mismatch");
    ures_close(numRes);

    UResourceBundle* ivecRes = ures_getByKeyWithFallback_nid_postfix(root, "ivec", nullptr, &status);
    Require(status == 0 && ivecRes != nullptr, "ures_getByKeyWithFallback failed");
    const std::int32_t* iv = ures_getIntVector_nid_postfix(ivecRes, &len, &status);
    Require(status == 0 && len == 3 && iv[2] == 300, "ures_getIntVector failed");
    ures_close(ivecRes);

    UResourceBundle* binRes = ures_getByKey(root, "bin", nullptr, &status);
    Require(status == 0 && binRes != nullptr, "ures_getByKey bin failed");
    const std::uint8_t* bp = ures_getBinary_nid_postfix(binRes, &len, &status);
    Require(status == 0 && len == 4 && bp[0] == 0xde, "ures_getBinary failed");
    ures_close(binRes);

    UResourceBundle* arrRes = ures_getByKey(root, "arr", nullptr, &status);
    Require(status == 0 && arrRes != nullptr && ures_getSize_nid_postfix(arrRes) == 2, "arr bundle failed");
    const char16_t* s0 = ures_getStringByIndex_nid_postfix(arrRes, 0, &len, &status);
    Require(status == 0 && len == 3 && s0[0] == u'o', "ures_getStringByIndex failed");
    UResourceBundle* elem1 = ures_getByIndex_nid_postfix(arrRes, 1, nullptr, &status);
    Require(status == 0 && elem1 != nullptr, "ures_getByIndex failed");
    const char16_t* s1 = ures_getString_nid_postfix(elem1, &len, &status);
    Require(status == 0 && len == 3 && s1[0] == u't', "ures_getString failed");
    ures_close(elem1);

    ures_resetIterator_nid_postfix(arrRes);
    const char* iterKey = nullptr;
    const char16_t* nextStr = ures_getNextString_nid_postfix(arrRes, &len, &iterKey, &status);
    Require(status == 0 && len == 3 && nextStr[0] == u'o', "ures_getNextString failed");
    UResourceBundle* nextRes = ures_getNextResource_nid_postfix(arrRes, nullptr, &status);
    Require(status == 0 && nextRes != nullptr, "ures_getNextResource failed");
    ures_close(nextRes);
    ures_close(arrRes);

    std::uint8_t keyVer[4]{};
    ures_getVersionByKey_nid_postfix(root, "Version", keyVer, &status);
    Require(status == 0 && keyVer[0] == 2 && keyVer[1] == 3, "ures_getVersionByKey failed");

    char subPath[] = "sub/leaf";
    UResourceBundle* subRes = ures_findSubResource_nid_postfix(root, subPath, nullptr, &status);
    Require(status == 0 && subRes != nullptr, "ures_findSubResource failed");
    const char16_t* leafStr = ures_getString_nid_postfix(subRes, &len, &status);
    Require(status == 0 && len == 9 && leafStr[0] == u'N', "sub/leaf value mismatch");
    ures_close(subRes);

    UResourceBundle* found = ures_findResource_nid_postfix("/testpkg/root/greeting", nullptr, &status);
    Require(status == 0 && found != nullptr, "ures_findResource failed");
    ures_close(found);

    UResourceBundle* direct = ures_openDirect_nid_postfix("testpkg", "root", &status);
    Require(status == 0 && direct != nullptr, "ures_openDirect failed");
    ures_close(direct);

    UResourceBundle* noDef = ures_openNoDefault_nid_postfix("testpkg", "root", &status);
    Require(status == 0 && noDef != nullptr, "ures_openNoDefault failed");
    ures_close(noDef);

    alignas(8) std::uint8_t stackBuf[200]{};
    auto* stackBundle = reinterpret_cast<UResourceBundle*>(stackBuf);
    ures_initStackObject_nid_postfix(stackBundle);
    ures_openFillIn_nid_postfix(stackBundle, "testpkg", "root", &status);
    Require(status <= 0, "ures_openFillIn failed");
    ures_close(stackBundle);

    ures_initStackObject_nid_postfix(stackBundle);
    ures_openDirectFillIn_nid_postfix(stackBundle, "testpkg", "root", &status);
    Require(status == 0, "ures_openDirectFillIn failed");
    ures_close(stackBundle);

    std::int32_t kwStatus = 0;
    UEnumeration* kw = ures_getKeywordValues_nid_postfix("testpkg", "calendar", &kwStatus);
    if (kw) uenum_close_nid_postfix(kw);
    Require(kwStatus == 0 || kwStatus == 2, "ures_getKeywordValues unexpected status");

    ures_close(root);
}

}

int main() {
    try {
        ApplicationHeapInitialize_nid_no_patch(ApplicationEmptyProcessParameters_nid_no_patch());
        const auto payload = BuildResPayload();
        TestLowLevelResApi(payload);
        const auto pkg = BuildPackageBlob(payload);
        TestHighLevelUresApi(pkg);
        LibcRunShutdown_nid_postfix();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        try { LibcRunShutdown_nid_postfix(); }
        catch (...) {}
        return 1;
    }
}
