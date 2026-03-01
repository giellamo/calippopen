#pragma once

// access_type.hpp — Object Dictionary entry access type for calippopen::core.
//
// AccessType classifies whether a CANopen OD entry can be read, written, or both.
// It is used as a compile-time template argument in OdEntry<> to enforce
// access control at the type level — no runtime checks needed.
//
// Constraints:
//   - Freestanding-safe: compiles with -ffreestanding -fno-exceptions -fno-rtti
//   - No preprocessor guards, no dynamic dispatch, no iostream
//   - Only headers from the ADR-003 allowlist: <cstdint>
//
// CiA 301 access attribute definitions:
//   ro  — Read-Only:  SDO/PDO read allowed, write rejected
//   rw  — Read-Write: both read and write allowed
//   wo  — Write-Only: SDO/PDO write allowed, read rejected (rare; e.g. NMT command)

#include <cstdint>

namespace calippopen {

// AccessType is an enum class with uint8_t underlying type so it can be stored
// compactly and used as a non-type template parameter in the OD DSL.
enum class AccessType : uint8_t {
    ReadOnly  = 0u,  // SDO/PDO read permitted; write always rejected
    ReadWrite = 1u,  // SDO/PDO read and write both permitted
    WriteOnly = 2u,  // SDO/PDO write permitted; read always rejected
};

} // namespace calippopen
