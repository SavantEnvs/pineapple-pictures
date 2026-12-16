// Per-input reset of libexiv2's process-global XMP state, shared by fuzz_metadata and pp_selftest.
//
// Exiv2::XmpParser::decode registers every XMP schema namespace it does not know yet
// (XmpProperties::registerNs) in exiv2's global nsRegistry_ and in the XMP Toolkit's own registry.
// Left alone, those registries grow with fuzzer-made namespaces and make later inputs depend on
// earlier ones (prefix collisions, the "No namespace info available for XMP prefix" path that
// Exiv2Wrapper::cacheSection handles). XmpParser::terminate() unregisters all custom namespaces and
// calls SXMPMeta::Terminate(); the next decode re-initialises the toolkit lazily (XmpParser::initialize).
#pragma once
#include <exiv2/exiv2.hpp>

namespace ppfuzz {

inline void resetExiv2State()
{
    Exiv2::XmpParser::terminate();
}

} // namespace ppfuzz
