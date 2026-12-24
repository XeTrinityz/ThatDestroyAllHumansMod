#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

// UE 4.22 as this game ships it, for xtkit's Unreal layer. These are the only compiled offsets we trust. Game classes are
// read through reflect::Offset instead, so a patch can't move them under us.
namespace xt::unreal::off
{
    inline constexpr size_t ObjectVTable = 0x0;
    inline constexpr size_t ObjectFlags = 0x8;
    inline constexpr size_t ObjectIndex = 0xC;
    inline constexpr size_t ObjectClass = 0x10;
    inline constexpr size_t ObjectName = 0x18;
    inline constexpr size_t ObjectOuter = 0x20;

    // An FNameEntry: which name it is, with the lowest bit set for a wide one, then the text.
    inline constexpr size_t NameEntryIndex = 0x8;
    inline constexpr size_t NameEntryText = 0xC;

    inline constexpr size_t FieldNext = 0x28;

    inline constexpr size_t StructSuper = 0x40;
    inline constexpr size_t StructChildren = 0x48;
    inline constexpr size_t StructSize = 0x50;

    inline constexpr size_t ClassCastFlags = 0xB8;
    inline constexpr size_t ClassDefaultObject = 0xF8;

    inline constexpr size_t FunctionFlags = 0x98;
    inline constexpr size_t FunctionFunc = 0xC0;

    inline constexpr size_t PropertyElementSize = 0x34;
    inline constexpr size_t PropertyFlags = 0x38;
    inline constexpr size_t PropertyOffset = 0x44;
    // A UProperty is 0x70 bytes, and what each kind adds starts there.
    inline constexpr size_t StructPropertyStruct = 0x70;
    inline constexpr size_t BoolPropertyByteOffset = 0x71;
    inline constexpr size_t BoolPropertyFieldMask = 0x73;
    inline constexpr size_t ArrayPropertyInner = 0x70;
    // UMapProperty: the key and value properties, then where the value sits in an element and how big one is.
    inline constexpr size_t MapPropertyValue = 0x78;
    inline constexpr size_t MapPropertyValueOffset = 0x80;
    inline constexpr size_t MapPropertyElementSize = 0x94;

    // FFrame::MostRecentPropertyAddress. Once a native function has read an out parameter, this points at it.
    inline constexpr size_t FrameMostRecentPropertyAddress = 0x30;

    inline constexpr int ProcessEventIndex = 0x40;

    // TSet's sparse array keeps its count of freed elements after the data and its allocation bits.
    inline constexpr size_t SetNumFreeIndices = 0x34;
    // Its allocation bits sit inline after the data, or on the heap once there are more than 128.
    inline constexpr size_t SetAllocationInline = 0x10;
    inline constexpr size_t SetAllocationHeap = 0x20;

    inline constexpr int32_t ClassDefaultObjectFlag = 0x10;
    inline constexpr int32_t ArchetypeObjectFlag = 0x20;
    // None of an object's own flags say it's dying in this engine.
    inline constexpr int32_t ObjectDying = 0;
    // EInternalObjectFlags on FUObjectItem. Pending kill and unreachable.
    inline constexpr int32_t ItemDying = 1 << 29 | 1 << 28;
    inline constexpr int32_t ItemAsyncLoading = 1 << 27;

    // Each finds an instruction that loads the global, with its address 3 bytes in and 7 bytes long.
    inline constexpr std::string_view GObjectsPattern = "48 8B 05 ?? ?? ?? ?? 48 8B 0C C8 48 8D 04 D1";
    // FName::GetNames, right where it checks for the table.
    inline constexpr std::string_view GNamesPattern = "48 8B 05 ?? ?? ?? ?? 48 85 C0 75 ?? B9 08 08 00 00 48 89";
    inline constexpr std::string_view GWorldPattern = "48 8B 1D ?? ?? ?? ?? 48 85 DB 74 ?? 41 B0 01";
    // The console manager made on first use, then its FindConsoleVariable.
    inline constexpr std::string_view ConsoleManagerPattern =
        "48 8B 0D ?? ?? ?? ?? 48 85 C9 75 0C E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 48 8D 15 ?? ?? ?? ?? FF 90 90 00 00 00";

    // Virtual function slots of IConsoleManager and IConsoleVariable, and the call to AsVariableInt.
    inline constexpr size_t ConsoleFindVariableSlot = 18;
    inline constexpr size_t ConsoleGetFlagsSlot = 3;
    inline constexpr size_t ConsoleSetSlot = 12;
    inline constexpr size_t ConsoleGetFloatSlot = 14;
    inline constexpr std::string_view AsVariableIntPattern = "48 8B 01 FF 50 38";
    // UTexture's render resource, the texture in that and the D3D11 view in that one. Read in UTextureRenderTarget's
    // reader and FD3D11TextureBase's constructor.
    inline constexpr size_t TextureResource = 0x60;
    inline constexpr size_t ResourceTexture = 0x28;
    inline constexpr size_t D3D11TextureView = 0xA8;
}
