#include "IntermediateRepresentation/IrBuilder.hpp"
#include "IntermediateRepresentation/IrOpcode.hpp"
#include "IntermediateRepresentation/IrProgram.hpp"
#include "RdnaDecoder/RdnaInstructionDecoder.hpp"
#include "RdnaDecoder/RdnaMemoryOpDecoder.hpp"
#include "Translation/TranslationContext.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

using namespace ShaderRecompiler;

namespace {

void Require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "Requirement failed: %s\n", message);
        std::abort();
    }
}

template <typename T, typename U>
void ExpectEq(const T& actual, const U& expected, const char* message) {
    if (actual != expected) {
        std::fprintf(stderr, "ExpectEq failed: %s\n", message);
        std::abort();
    }
}
#define EXPECT_EQ(a, b) ExpectEq((a), (b), #a " == " #b)

void ExpectThrows(const std::array<std::uint32_t, 2>& words, const char* expectedMessage) {
    bool threw = false;
    try {
        (void)DecodeRdnaMemoryOp(std::span<const std::uint32_t>(words), 0u);
    } catch (const std::runtime_error& e) {
        threw = true;
        EXPECT_EQ(std::string_view(e.what()), std::string_view(expectedMessage));
    }
    EXPECT_EQ(threw, true);
}

void TestScalarLoadCacheFlags() {
    for (std::uint32_t opcode = 0; opcode <= 0x0cu; ++opcode) {
        for (const bool dlc : {false, true}) {
            for (const bool glc : {false, true}) {
                const auto word0 = 0xf4000404u | (opcode << 18u) | (dlc ? 0x4000u : 0u) | (glc ? 0x10000u : 0u);
                const std::array words{word0, 0x18000124u};
                const auto inst = DecodeRdnaInstruction(0u, words, 0u);
                EXPECT_EQ(inst.dlc, dlc);
                EXPECT_EQ(inst.glc, glc);
            }
        }
    }
}

void TestScalarStores() {
    struct Entry {
        std::uint32_t opcode;
        RdnaOpcode rdnaOpcode;
        IrOpcode irOpcode;
        std::uint32_t dataDwords;
        bool raw;
    };
    constexpr std::array<Entry, 6> entries = {{
        {0x10u, RdnaOpcode::SStoreDword, IrOpcode::StoreAddressU32, 1u, true},
        {0x11u, RdnaOpcode::SStoreDwordx2, IrOpcode::StoreAddressU32, 2u, true},
        {0x12u, RdnaOpcode::SStoreDwordx4, IrOpcode::StoreAddressU32, 4u, true},
        {0x18u, RdnaOpcode::SBufferStoreDword, IrOpcode::StoreBufferU32, 1u, false},
        {0x19u, RdnaOpcode::SBufferStoreDwordx2, IrOpcode::StoreBufferU32, 2u, false},
        {0x1au, RdnaOpcode::SBufferStoreDwordx4, IrOpcode::StoreBufferU32, 4u, false},
    }};

    for (const auto& entry : entries) {
        constexpr std::uint32_t sdata = 12u;
        constexpr std::uint32_t sbase = 4u;
        constexpr std::uint32_t soffset = 20u;
        constexpr std::uint32_t immediate = 0x123u;
        const std::uint32_t word0 = (0x3du << 26u) | (entry.opcode << 18u) | (sdata << 6u) | sbase;
        const std::uint32_t word1 = (soffset << 25u) | immediate;
        const std::array words{word0, word1};
        const RdnaInstruction inst = DecodeRdnaInstruction(0x80u, words, 0u);

        EXPECT_EQ(inst.family, RdnaInstructionFamily::SMEM);
        EXPECT_EQ(inst.op, entry.rdnaOpcode);
        EXPECT_EQ(inst.destination.kind, RdnaOperandKind::ScalarRegister);
        EXPECT_EQ(inst.destination.reg, sdata);
        EXPECT_EQ(inst.source0.kind, RdnaOperandKind::ScalarRegister);
        EXPECT_EQ(inst.source0.reg, sbase * 2u);
        EXPECT_EQ(inst.source1.kind, RdnaOperandKind::ScalarRegister);
        EXPECT_EQ(inst.source1.reg, soffset);
        EXPECT_EQ(inst.memoryOffset, static_cast<std::int32_t>(immediate));
        EXPECT_EQ(inst.dataDwordCount, entry.dataDwords);
        EXPECT_EQ(inst.dataBits, 32u);

        IrProgram program;
        auto& block = program.CreateBlock();
        program.SetEntryBlock(block);
        TranslationContext context(program, block, 256);
        context.TranslateInstruction(inst);

        std::uint32_t storeCount = 0u;
        bool foundAddressResource = false;
        bool foundBufferResource = false;
        for (const auto* value : block.Instructions()) {
            if (value->Opcode() == IrOpcode::GetAddressResource) foundAddressResource = true;
            if (value->Opcode() == IrOpcode::GetBufferResource) foundBufferResource = true;
            if (value->Opcode() != entry.irOpcode) continue;
            const MemoryInfo& memory = program.Resources().memoryInfo[value->Flags<MemoryFlags>().index];
            EXPECT_EQ(memory.kind, entry.raw ? ResourceKind::ScalarAddress : ResourceKind::ScalarBuffer);
            EXPECT_EQ(memory.offset, immediate + storeCount * 4u);
            EXPECT_EQ(memory.componentIndex, storeCount);
            EXPECT_EQ(value->ArgumentCount(), entry.raw ? 5u : 6u);
            const IrValue* data = value->Argument(entry.raw ? 3u : 4u)->Resolve();
            EXPECT_EQ(data->Opcode(), IrOpcode::GetScalarRegister);
            EXPECT_EQ(data->Argument(0u)->Register().index, sdata + storeCount);
            ++storeCount;
        }
        EXPECT_EQ(storeCount, entry.dataDwords);
        EXPECT_EQ(foundAddressResource, entry.raw);
        EXPECT_EQ(foundBufferResource, !entry.raw);
    }
}

void TestScalarAtomics32() {
    struct Entry {
        std::uint32_t opcode;
        RdnaOpcode rdnaOpcode;
        IrOpcode irOpcode;
        bool compare;
    };
    constexpr std::array<Entry, 13> entries = {{
        {0x80u, RdnaOpcode::SAtomicSwap, IrOpcode::AddressAtomicSwap32, false},
        {0x81u, RdnaOpcode::SAtomicCmpswap, IrOpcode::AddressAtomicCmpSwap32, true},
        {0x82u, RdnaOpcode::SAtomicAdd, IrOpcode::AddressAtomicIAdd32, false},
        {0x83u, RdnaOpcode::SAtomicSub, IrOpcode::AddressAtomicISub32, false},
        {0x84u, RdnaOpcode::SAtomicSmin, IrOpcode::AddressAtomicSMin32, false},
        {0x85u, RdnaOpcode::SAtomicUmin, IrOpcode::AddressAtomicUMin32, false},
        {0x86u, RdnaOpcode::SAtomicSmax, IrOpcode::AddressAtomicSMax32, false},
        {0x87u, RdnaOpcode::SAtomicUmax, IrOpcode::AddressAtomicUMax32, false},
        {0x88u, RdnaOpcode::SAtomicAnd, IrOpcode::AddressAtomicAnd32, false},
        {0x89u, RdnaOpcode::SAtomicOr, IrOpcode::AddressAtomicOr32, false},
        {0x8au, RdnaOpcode::SAtomicXor, IrOpcode::AddressAtomicXor32, false},
        {0x8bu, RdnaOpcode::SAtomicInc, IrOpcode::AddressAtomicInc32, false},
        {0x8cu, RdnaOpcode::SAtomicDec, IrOpcode::AddressAtomicDec32, false},
    }};

    for (const auto& entry : entries) {
        for (const bool glc : {false, true}) {
            constexpr std::uint32_t sdata = 12u;
            constexpr std::uint32_t sbase = 4u;
            constexpr std::uint32_t soffset = 20u;
            constexpr std::uint32_t immediate = 0x124u;
            const std::uint32_t word0 = (0x3du << 26u) | (entry.opcode << 18u) | (glc ? (1u << 16u) : 0u) | (sdata << 6u) | sbase;
            const std::uint32_t word1 = (soffset << 25u) | immediate;
            const std::array words{word0, word1};
            const RdnaInstruction inst = DecodeRdnaInstruction(0x80u, words, 0u);

            EXPECT_EQ(inst.family, RdnaInstructionFamily::SMEM);
            EXPECT_EQ(inst.op, entry.rdnaOpcode);
            EXPECT_EQ(inst.glc, glc);
            EXPECT_EQ(inst.destination.kind, RdnaOperandKind::ScalarRegister);
            EXPECT_EQ(inst.destination.reg, sdata);
            EXPECT_EQ(inst.source0.kind, RdnaOperandKind::ScalarRegister);
            EXPECT_EQ(inst.source0.reg, sbase * 2u);
            EXPECT_EQ(inst.source1.kind, RdnaOperandKind::ScalarRegister);
            EXPECT_EQ(inst.source1.reg, soffset);
            EXPECT_EQ(inst.memoryOffset, static_cast<std::int32_t>(immediate));
            EXPECT_EQ(inst.dataDwordCount, 1u);
            EXPECT_EQ(inst.dataBits, 32u);

            IrProgram program;
            auto& block = program.CreateBlock();
            program.SetEntryBlock(block);
            TranslationContext context(program, block, 256);
            context.TranslateInstruction(inst);

            bool foundAddressResource = false;
            bool foundAtomic = false;
            bool foundSetScalar = false;
            for (const auto* value : block.Instructions()) {
                if (value->Opcode() == IrOpcode::GetAddressResource) foundAddressResource = true;
                if (value->Opcode() == entry.irOpcode) {
                    foundAtomic = true;
                    const MemoryInfo& memory = program.Resources().memoryInfo[value->Flags<MemoryFlags>().index];
                    EXPECT_EQ(memory.kind, ResourceKind::ScalarAddress);
                    EXPECT_EQ(memory.offset, immediate);
                    EXPECT_EQ(value->ArgumentCount(), entry.compare ? 6u : 5u);
                    const IrValue* data = value->Argument(3u)->Resolve();
                    EXPECT_EQ(data->Opcode(), IrOpcode::GetScalarRegister);
                    EXPECT_EQ(data->Argument(0u)->Register().index, entry.compare ? sdata + 1u : sdata);
                    if (entry.compare) {
                        const IrValue* comparator = value->Argument(4u)->Resolve();
                        EXPECT_EQ(comparator->Opcode(), IrOpcode::GetScalarRegister);
                        EXPECT_EQ(comparator->Argument(0u)->Register().index, sdata);
                    }
                }
                if (value->Opcode() == IrOpcode::SetScalarRegister && value->Argument(0u)->Register().index == sdata) {
                    foundSetScalar = true;
                }
            }
            EXPECT_EQ(foundAddressResource, true);
            EXPECT_EQ(foundAtomic, true);
            EXPECT_EQ(foundSetScalar, glc);
        }
    }

    {
        constexpr std::uint32_t sdata = 8u;
        constexpr std::uint32_t soffset = 22u;
        constexpr std::uint32_t immediate = 0x40u;
        const std::uint32_t word0 = (0x3du << 26u) | (0x82u << 18u) | (1u << 16u) | (sdata << 6u) | 53u;
        const std::uint32_t word1 = (soffset << 25u) | immediate;
        const RdnaInstruction inst = DecodeRdnaInstruction(0x40u, std::array{word0, word1}, 0u);
        EXPECT_EQ(inst.op, RdnaOpcode::SAtomicAdd);
        EXPECT_EQ(inst.source0.kind, RdnaOperandKind::VccLo);
        EXPECT_EQ(inst.glc, true);

        IrProgram program;
        auto& block = program.CreateBlock();
        program.SetEntryBlock(block);
        TranslationContext context(program, block, 256);
        context.TranslateInstruction(inst);

        bool foundAtomic = false;
        for (const auto* value : block.Instructions()) {
            if (value->Opcode() != IrOpcode::AddressAtomicIAdd32) continue;
            foundAtomic = true;
            EXPECT_EQ(program.Resources().memoryInfo[value->Flags<MemoryFlags>().index].kind, ResourceKind::ScalarAddress);
        }
        EXPECT_EQ(foundAtomic, true);
    }
}

void ExpectScalarU64(const IrValue* value, std::uint32_t low, std::uint32_t high) {
    const IrValue* pair = value->Resolve();
    EXPECT_EQ(pair->Opcode(), IrOpcode::CompositeConstructU64);
    const IrValue* lo = pair->Argument(0u)->Resolve();
    const IrValue* hi = pair->Argument(1u)->Resolve();
    EXPECT_EQ(lo->Opcode(), IrOpcode::GetScalarRegister);
    EXPECT_EQ(hi->Opcode(), IrOpcode::GetScalarRegister);
    EXPECT_EQ(lo->Argument(0u)->Register().index, low);
    EXPECT_EQ(hi->Argument(0u)->Register().index, high);
}

void TestScalarAtomics64() {
    struct Entry {
        std::uint32_t opcode;
        RdnaOpcode rdnaOpcode;
        IrOpcode irOpcode;
        bool compare;
    };
    constexpr std::array<Entry, 13> entries = {{
        {0xa0u, RdnaOpcode::SAtomicSwapX2, IrOpcode::AddressAtomicSwap64, false},
        {0xa1u, RdnaOpcode::SAtomicCmpswapX2, IrOpcode::AddressAtomicCmpSwap64, true},
        {0xa2u, RdnaOpcode::SAtomicAddX2, IrOpcode::AddressAtomicIAdd64, false},
        {0xa3u, RdnaOpcode::SAtomicSubX2, IrOpcode::AddressAtomicISub64, false},
        {0xa4u, RdnaOpcode::SAtomicSminX2, IrOpcode::AddressAtomicSMin64, false},
        {0xa5u, RdnaOpcode::SAtomicUminX2, IrOpcode::AddressAtomicUMin64, false},
        {0xa6u, RdnaOpcode::SAtomicSmaxX2, IrOpcode::AddressAtomicSMax64, false},
        {0xa7u, RdnaOpcode::SAtomicUmaxX2, IrOpcode::AddressAtomicUMax64, false},
        {0xa8u, RdnaOpcode::SAtomicAndX2, IrOpcode::AddressAtomicAnd64, false},
        {0xa9u, RdnaOpcode::SAtomicOrX2, IrOpcode::AddressAtomicOr64, false},
        {0xaau, RdnaOpcode::SAtomicXorX2, IrOpcode::AddressAtomicXor64, false},
        {0xabu, RdnaOpcode::SAtomicIncX2, IrOpcode::AddressAtomicInc64, false},
        {0xacu, RdnaOpcode::SAtomicDecX2, IrOpcode::AddressAtomicDec64, false},
    }};

    for (const auto& entry : entries) {
        for (const bool glc : {false, true}) {
            constexpr std::uint32_t sdata = 12u;
            constexpr std::uint32_t sbase = 4u;
            constexpr std::uint32_t soffset = 20u;
            constexpr std::uint32_t immediate = 0x128u;
            const std::uint32_t word0 = (0x3du << 26u) | (entry.opcode << 18u) | (glc ? (1u << 16u) : 0u) | (sdata << 6u) | sbase;
            const std::uint32_t word1 = (soffset << 25u) | immediate;
            const std::array words{word0, word1};
            const RdnaInstruction inst = DecodeRdnaInstruction(0x100u, words, 0u);

            EXPECT_EQ(inst.family, RdnaInstructionFamily::SMEM);
            EXPECT_EQ(inst.op, entry.rdnaOpcode);
            EXPECT_EQ(inst.opcodeId, entry.opcode);
            EXPECT_EQ(inst.glc, glc);
            EXPECT_EQ(inst.dlc, false);
            EXPECT_EQ(inst.destination.kind, RdnaOperandKind::ScalarRegister);
            EXPECT_EQ(inst.destination.reg, sdata);
            EXPECT_EQ(inst.source0.kind, RdnaOperandKind::ScalarRegister);
            EXPECT_EQ(inst.source0.reg, sbase * 2u);
            EXPECT_EQ(inst.source1.kind, RdnaOperandKind::ScalarRegister);
            EXPECT_EQ(inst.source1.reg, soffset);
            EXPECT_EQ(inst.sourceCount, 2u);
            EXPECT_EQ(inst.memoryOffset, immediate);
            EXPECT_EQ(inst.dataDwordCount, 2u);
            EXPECT_EQ(inst.dataBits, 32u);

            IrProgram program;
            auto& block = program.CreateBlock();
            program.SetEntryBlock(block);
            TranslationContext context(program, block, 256);
            context.TranslateInstruction(inst);

            bool foundAddressResource = false;
            std::uint32_t atomicCount = 0u;
            std::array<std::uint32_t, 4> writes{};
            std::uint32_t setCount = 0u;
            for (const auto* value : block.Instructions()) {
                if (value->Opcode() == IrOpcode::GetAddressResource) foundAddressResource = true;
                if (value->Opcode() == IrOpcode::SetScalarRegister) {
                    ++setCount;
                    const std::uint32_t index = value->Argument(0u)->Register().index;
                    if (index >= sdata && index < sdata + 4u) ++writes[index - sdata];
                    const IrValue* stored = value->Argument(1u)->Resolve();
                    EXPECT_EQ(stored->Opcode(), IrOpcode::CompositeExtractU64);
                    EXPECT_EQ(stored->Argument(0u)->Resolve()->Opcode(), entry.irOpcode);
                    EXPECT_EQ(stored->Argument(1u)->HasImmediate(), true);
                    EXPECT_EQ(stored->Argument(1u)->ImmediateU32(), index - sdata);
                }
                if (value->Opcode() != entry.irOpcode) continue;
                ++atomicCount;
                EXPECT_EQ(value->Type(), IrType::U64);
                const MemoryInfo& memory = program.Resources().memoryInfo[value->Flags<MemoryFlags>().index];
                EXPECT_EQ(memory.kind, ResourceKind::ScalarAddress);
                EXPECT_EQ(memory.offset, immediate);
                EXPECT_EQ(memory.dataDwords, 2u);
                EXPECT_EQ(memory.dataBits, 32u);
                EXPECT_EQ(memory.componentCount, 2u);
                EXPECT_EQ(memory.componentIndex, 0u);
                EXPECT_EQ(value->ArgumentCount(), entry.compare ? 6u : 5u);
                EXPECT_EQ(value->Argument(0u)->Resolve()->Opcode(), IrOpcode::GetAddressResource);
                const IrValue* offset = value->Argument(1u)->Resolve();
                EXPECT_EQ(offset->Opcode(), IrOpcode::GetScalarRegister);
                EXPECT_EQ(offset->Argument(0u)->Register().index, soffset);
                EXPECT_EQ(value->Argument(2u)->HasImmediate(), true);
                EXPECT_EQ(value->Argument(2u)->ImmediateU32(), 0u);
                if (entry.compare) {
                    ExpectScalarU64(value->Argument(3u), sdata + 2u, sdata + 3u);
                    ExpectScalarU64(value->Argument(4u), sdata, sdata + 1u);
                } else {
                    ExpectScalarU64(value->Argument(3u), sdata, sdata + 1u);
                }
                const IrValue* active = value->Argument(value->ArgumentCount() - 1u)->Resolve();
                EXPECT_EQ(active->Type(), IrType::Bool);
                EXPECT_EQ(active->HasImmediate(), true);
                EXPECT_EQ(active->ImmediateU32(), 1u);
            }
            EXPECT_EQ(foundAddressResource, true);
            EXPECT_EQ(atomicCount, 1u);
            EXPECT_EQ(setCount, glc ? 2u : 0u);
            EXPECT_EQ(writes[0], glc ? 1u : 0u);
            EXPECT_EQ(writes[1], glc ? 1u : 0u);
            EXPECT_EQ(writes[2], 0u);
            EXPECT_EQ(writes[3], 0u);
        }
    }

    {
        constexpr std::uint32_t sdata = 8u;
        constexpr std::uint32_t soffset = 22u;
        constexpr std::uint32_t immediate = 0x1fffffu;
        const std::uint32_t word0 = (0x3du << 26u) | (0xa2u << 18u) | (1u << 16u) | (sdata << 6u) | 53u;
        const std::uint32_t word1 = (soffset << 25u) | immediate;
        const RdnaInstruction inst = DecodeRdnaInstruction(0x40u, std::array{word0, word1}, 0u);
        EXPECT_EQ(inst.op, RdnaOpcode::SAtomicAddX2);
        EXPECT_EQ(inst.source0.kind, RdnaOperandKind::VccLo);
        EXPECT_EQ(inst.glc, true);
        EXPECT_EQ(inst.memoryOffset, 0xffffffffu);
        EXPECT_EQ(inst.dataDwordCount, 2u);

        IrProgram program;
        auto& block = program.CreateBlock();
        program.SetEntryBlock(block);
        TranslationContext context(program, block, 256);
        context.TranslateInstruction(inst);

        bool foundAtomic = false;
        std::uint32_t setLow = 0u;
        std::uint32_t setHigh = 0u;
        for (const auto* value : block.Instructions()) {
            if (value->Opcode() == IrOpcode::SetScalarRegister && value->Argument(0u)->Register().index == sdata) ++setLow;
            if (value->Opcode() == IrOpcode::SetScalarRegister && value->Argument(0u)->Register().index == sdata + 1u) ++setHigh;
            if (value->Opcode() != IrOpcode::AddressAtomicIAdd64) continue;
            foundAtomic = true;
            const MemoryInfo& memory = program.Resources().memoryInfo[value->Flags<MemoryFlags>().index];
            EXPECT_EQ(memory.kind, ResourceKind::ScalarAddress);
            EXPECT_EQ(memory.offset, 0xffffffffu);
            EXPECT_EQ(memory.dataDwords, 2u);
            ExpectScalarU64(value->Argument(3u), sdata, sdata + 1u);
            const IrValue* resource = value->Argument(0u)->Resolve();
            EXPECT_EQ(resource->Opcode(), IrOpcode::GetAddressResource);
            EXPECT_EQ(resource->Argument(0u)->Resolve()->Opcode(), IrOpcode::GetVccLo);
            EXPECT_EQ(resource->Argument(1u)->Resolve()->Opcode(), IrOpcode::GetVccHi);
        }
        EXPECT_EQ(foundAtomic, true);
        EXPECT_EQ(setLow, 1u);
        EXPECT_EQ(setHigh, 1u);
    }
}

void TestDsWriteAddtidTolerance() {
    constexpr std::array<std::uint32_t, 3> data1Values = {0u, 42u, 255u};
    for (const std::uint32_t data1 : data1Values) {
        const std::uint32_t word0 = 0xDAC00000u;
        const std::uint32_t word1 = (data1 << 16) | (5u << 8);
        const std::array<std::uint32_t, 2> words = {word0, word1};
        const RdnaInstruction inst = DecodeRdnaMemoryOp(std::span<const std::uint32_t>(words), 0u);

        EXPECT_EQ(inst.family, RdnaInstructionFamily::DS);
        EXPECT_EQ(inst.op, RdnaOpcode::DsWriteAddtidB32);
        EXPECT_EQ(inst.sourceCount, 1u);
        EXPECT_EQ(inst.source1.kind, RdnaOperandKind::VectorRegister);
        EXPECT_EQ(inst.source1.reg, 5u);
        EXPECT_EQ(inst.source2.kind, RdnaOperandKind::VectorRegister);
        EXPECT_EQ(inst.source2.reg, data1);

        IrProgram program;
        auto& block = program.CreateBlock();
        program.SetEntryBlock(block);
        TranslationContext context(program, block, 256);
        context.TranslateInstruction(inst);

        bool foundLaneId = false;
        bool foundWriteShared = false;
        for (const auto* val : block.Instructions()) {
            if (val->Opcode() == IrOpcode::LaneId) {
                foundLaneId = true;
            }
            if (val->Opcode() == IrOpcode::WriteSharedU32) {
                foundWriteShared = true;
            }
        }
        EXPECT_EQ(foundLaneId, true);
        EXPECT_EQ(foundWriteShared, true);
    }
}

void TestDsReadAddtidTolerance() {
    constexpr std::array<std::pair<std::uint32_t, std::uint32_t>, 4> dataPairs = {{
        {0u, 0u},
        {17u, 0u},
        {0u, 88u},
        {255u, 255u}
    }};

    for (const auto& [data0, data1] : dataPairs) {
        const std::uint32_t word0 = 0xDAC40000u;
        const std::uint32_t word1 = (7u << 24) | (data1 << 16) | (data0 << 8);
        const std::array<std::uint32_t, 2> words = {word0, word1};
        const RdnaInstruction inst = DecodeRdnaMemoryOp(std::span<const std::uint32_t>(words), 0u);

        EXPECT_EQ(inst.family, RdnaInstructionFamily::DS);
        EXPECT_EQ(inst.op, RdnaOpcode::DsReadAddtidB32);
        EXPECT_EQ(inst.sourceCount, 0u);
        EXPECT_EQ(inst.destination.kind, RdnaOperandKind::VectorRegister);
        EXPECT_EQ(inst.destination.reg, 7u);

        IrProgram program;
        auto& block = program.CreateBlock();
        program.SetEntryBlock(block);
        TranslationContext context(program, block, 256);
        context.TranslateInstruction(inst);

        bool foundLaneId = false;
        bool foundLoadShared = false;
        bool foundSetDest = false;
        for (const auto* val : block.Instructions()) {
            if (val->Opcode() == IrOpcode::LaneId) {
                foundLaneId = true;
            }
            if (val->Opcode() == IrOpcode::LoadSharedU32) {
                foundLoadShared = true;
            }
            if (val->Opcode() == IrOpcode::SetVectorRegister && val->Argument(0)->Register().index == 7u) {
                foundSetDest = true;
            }
        }
        EXPECT_EQ(foundLaneId, true);
        EXPECT_EQ(foundLoadShared, true);
        EXPECT_EQ(foundSetDest, true);
    }
}

void Test64BitScalarDescriptorVccLoAndRefusals() {
    {
        const std::uint32_t word0 = 0xDC308000u;
        const std::uint32_t word1 = (1u << 24) | (106u << 16);
        const std::array<std::uint32_t, 2> words = {word0, word1};
        const RdnaInstruction inst = DecodeRdnaMemoryOp(std::span<const std::uint32_t>(words), 0u);

        EXPECT_EQ(inst.family, RdnaInstructionFamily::FLAT);
        EXPECT_EQ(inst.op, RdnaOpcode::FlatLoadDword);
        EXPECT_EQ(inst.source0.kind, RdnaOperandKind::VectorRegister);
        EXPECT_EQ(inst.source0.reg, 0u);
        EXPECT_EQ(inst.source1.kind, RdnaOperandKind::VccLo);

        IrProgram program;
        auto& block = program.CreateBlock();
        program.SetEntryBlock(block);
        TranslationContext context(program, block, 256);
        context.TranslateInstruction(inst);

        bool foundAddressResource = false;
        bool foundLoadAddress = false;
        for (const auto* val : block.Instructions()) {
            if (val->Opcode() == IrOpcode::GetAddressResource) {
                foundAddressResource = true;
            }
            if (val->Opcode() == IrOpcode::LoadAddressU32) {
                foundLoadAddress = true;
            }
        }
        EXPECT_EQ(foundAddressResource, true);
        EXPECT_EQ(foundLoadAddress, true);
    }

    {
        const std::uint32_t word0 = 0xDC708000u;
        const std::uint32_t word1 = (106u << 16) | (4u << 8);
        const std::array<std::uint32_t, 2> words = {word0, word1};
        const RdnaInstruction inst = DecodeRdnaMemoryOp(std::span<const std::uint32_t>(words), 0u);

        EXPECT_EQ(inst.family, RdnaInstructionFamily::FLAT);
        EXPECT_EQ(inst.op, RdnaOpcode::FlatStoreDword);
        EXPECT_EQ(inst.destination.kind, RdnaOperandKind::VectorRegister);
        EXPECT_EQ(inst.destination.reg, 4u);
        EXPECT_EQ(inst.source0.kind, RdnaOperandKind::VectorRegister);
        EXPECT_EQ(inst.source0.reg, 0u);
        EXPECT_EQ(inst.source1.kind, RdnaOperandKind::VccLo);

        IrProgram program;
        auto& block = program.CreateBlock();
        program.SetEntryBlock(block);
        TranslationContext context(program, block, 256);
        context.TranslateInstruction(inst);

        bool foundAddressResource = false;
        bool foundStoreAddress = false;
        for (const auto* val : block.Instructions()) {
            if (val->Opcode() == IrOpcode::GetAddressResource) {
                foundAddressResource = true;
            }
            if (val->Opcode() == IrOpcode::StoreAddressU32) {
                foundStoreAddress = true;
            }
        }
        EXPECT_EQ(foundAddressResource, true);
        EXPECT_EQ(foundStoreAddress, true);
    }

    ExpectThrows({0xDC588000u, 0x056B0000u}, "global_load_dword_addtid supports only an SGPR pair as base address");
    ExpectThrows({0xDC588000u, 0x007E0000u}, "global_load_dword_addtid supports only an SGPR pair as base address");
    ExpectThrows({0xDC588000u, 0x00690000u}, "global_load_dword_addtid supports only an SGPR pair as base address");

    ExpectThrows({0xDC708000u, 0x007E0201u}, "FLAT scalar address register range overflow");
    ExpectThrows({0xDC308000u, 0x046B0001u}, "FLAT scalar address register range overflow");
    ExpectThrows({0xDCC88000u, 0x007C0201u}, "FLAT scalar address register range overflow");
    ExpectThrows({0xDC308000u, 0x00690001u}, "FLAT scalar address register range overflow");
}

void TestDsSrc2_64BitOperations() {
    struct Entry {
        std::uint32_t encoding;
        RdnaOpcode rdnaOpcode;
        IrOpcode irOpcode;
        bool isWrite;
    };
    constexpr std::array<Entry, 15> entries = {{
        {0xc0u, RdnaOpcode::DsAddSrc2U64, IrOpcode::SharedAtomicIAdd64, false},
        {0xc1u, RdnaOpcode::DsSubSrc2U64, IrOpcode::SharedAtomicISub64, false},
        {0xc2u, RdnaOpcode::DsRsubSrc2U64, IrOpcode::SharedAtomicRsub64, false},
        {0xc3u, RdnaOpcode::DsIncSrc2U64, IrOpcode::SharedAtomicInc64, false},
        {0xc4u, RdnaOpcode::DsDecSrc2U64, IrOpcode::SharedAtomicDec64, false},
        {0xc5u, RdnaOpcode::DsMinSrc2I64, IrOpcode::SharedAtomicSMin64, false},
        {0xc6u, RdnaOpcode::DsMaxSrc2I64, IrOpcode::SharedAtomicSMax64, false},
        {0xc7u, RdnaOpcode::DsMinSrc2U64, IrOpcode::SharedAtomicUMin64, false},
        {0xc8u, RdnaOpcode::DsMaxSrc2U64, IrOpcode::SharedAtomicUMax64, false},
        {0xc9u, RdnaOpcode::DsAndSrc2B64, IrOpcode::SharedAtomicAnd64, false},
        {0xcau, RdnaOpcode::DsOrSrc2B64, IrOpcode::SharedAtomicOr64, false},
        {0xcbu, RdnaOpcode::DsXorSrc2B64, IrOpcode::SharedAtomicXor64, false},
        {0xcdu, RdnaOpcode::DsWriteSrc2B64, IrOpcode::WriteSharedU32x2, true},
        {0xd2u, RdnaOpcode::DsMinSrc2F64, IrOpcode::SharedAtomicFMin64, false},
        {0xd3u, RdnaOpcode::DsMaxSrc2F64, IrOpcode::SharedAtomicFMax64, false},
    }};

    for (const auto& entry : entries) {
        const std::uint32_t posWord0 = (0x36u << 26u) | (entry.encoding << 18u) | 4u;
        const std::uint32_t word1 = 3u;
        const std::array<std::uint32_t, 2> posWords = {posWord0, word1};
        const RdnaInstruction inst = DecodeRdnaMemoryOp(std::span<const std::uint32_t>(posWords), 0u);

        EXPECT_EQ(inst.family, RdnaInstructionFamily::DS);
        EXPECT_EQ(inst.op, entry.rdnaOpcode);
        EXPECT_EQ(inst.dataDwordCount, 2u);
        EXPECT_EQ(inst.dataBits, 32u);
        EXPECT_EQ(inst.sourceCount, 1u);
        EXPECT_EQ(inst.source0.kind, RdnaOperandKind::VectorRegister);
        EXPECT_EQ(inst.source0.reg, 3u);
        EXPECT_EQ(inst.memoryOffset, 0);
        EXPECT_EQ(inst.secondaryOffset, 16);

        IrProgram program;
        auto& block = program.CreateBlock();
        program.SetEntryBlock(block);
        TranslationContext context(program, block, 256);
        context.TranslateInstruction(inst);

        bool foundLoad = false;
        bool foundConstructU64 = false;
        bool foundOp = false;
        for (const auto* val : block.Instructions()) {
            if (val->Opcode() == IrOpcode::LoadSharedU32x2) {
                foundLoad = true;
                EXPECT_EQ(program.Resources().memoryInfo[val->Flags<MemoryFlags>().index].offset, 16);
            }
            if (val->Opcode() == IrOpcode::CompositeConstructU64) {
                foundConstructU64 = true;
            }
            if (val->Opcode() == entry.irOpcode) {
                foundOp = true;
                EXPECT_EQ(program.Resources().memoryInfo[val->Flags<MemoryFlags>().index].offset, 0);
            }
        }
        EXPECT_EQ(foundLoad, true);
        EXPECT_EQ(foundConstructU64, !entry.isWrite);
        EXPECT_EQ(foundOp, true);

        const std::uint32_t negOffset = 0x7ffeu;
        const std::uint32_t negWord0 = (0x36u << 26u) | (entry.encoding << 18u) | negOffset;
        const RdnaInstruction negInst = DecodeRdnaMemoryOp(std::span<const std::uint32_t>(std::array{negWord0, word1}), 0u);
        EXPECT_EQ(negInst.secondaryOffset, -8);

        const std::uint32_t addrOffsetWord0 = (0x36u << 26u) | (entry.encoding << 18u) | (0x80u << 8u);
        ExpectThrows({addrOffsetWord0, word1}, "DS src2 operation with the offset taken from the address is not supported");
    }

    const std::uint32_t gdsWord0 = (0x36u << 26u) | (0xc0u << 18u) | (1u << 17u) | 2u;
    const RdnaInstruction gdsInst = DecodeRdnaMemoryOp(std::span<const std::uint32_t>(std::array{gdsWord0, 0u}), 0u);
    IrProgram program;
    auto& block = program.CreateBlock();
    program.SetEntryBlock(block);
    TranslationContext context(program, block, 256);
    bool gdsThrew = false;
    try {
        context.TranslateInstruction(gdsInst);
    } catch (const std::runtime_error& e) {
        gdsThrew = true;
        EXPECT_EQ(std::string_view(e.what()), std::string_view("GDS src2 operations are not supported"));
    }
    EXPECT_EQ(gdsThrew, true);
}

}

int main() {
    TestScalarLoadCacheFlags();
    TestScalarStores();
    TestScalarAtomics32();
    TestScalarAtomics64();
    TestDsWriteAddtidTolerance();
    TestDsReadAddtidTolerance();
    Test64BitScalarDescriptorVccLoAndRefusals();
    TestDsSrc2_64BitOperations();
    return 0;
}
