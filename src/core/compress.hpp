#pragma once

#include "types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace sss {

// UTF-8 <-> UTF-16 (Windows wstring) conversion helpers
std::string wide_to_utf8(const std::wstring& w);
std::wstring utf8_to_wide(const std::string& u);

// Pack one or more files/directories into a USTAR/PAX TAR stream
Status pack_paths_to_tar(
    const std::vector<std::wstring>& paths,
    std::vector<uint8_t>& tar_out,
    const ProgressCallback& progress = nullptr);

// Extract a TAR stream into out_dir with strict path-traversal (Zip-Slip) protection
Status unpack_tar_to_dir(
    const uint8_t* tar_data, size_t tar_len,
    const std::wstring& out_dir,
    const ProgressCallback& progress = nullptr);

// Compress / Decompress using Windows built-in cabinet.dll algorithms (MSZIP / XPRESS_HUFF / LZMS)
Status compress_buffer(
    const uint8_t* input, size_t len,
    CompressMode mode,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress = nullptr);

Status decompress_buffer(
    const uint8_t* input, size_t len,
    CompressMode expected_mode,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress = nullptr);

} // namespace sss
