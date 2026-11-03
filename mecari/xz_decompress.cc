// Copyright 2026 Google LLC.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "mecari/xz_decompress.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/string_view.h"
#include "lzma.h"

namespace mecari {

namespace {

template <typename AppendToOutputFn>
absl::Status XzDecompress(absl::string_view compressed, std::size_t buffer_size,
                          AppendToOutputFn append_to_output_fn) {
  lzma_stream strm = LZMA_STREAM_INIT;

  std::size_t num_read = 0;

  // Input and output buffers
  std::vector<std::uint8_t> in_buf(buffer_size);
  std::vector<std::uint8_t> out_buf(buffer_size);

  strm.avail_in = 0;
  strm.next_in = in_buf.data();
  strm.avail_out = buffer_size;
  strm.next_out = out_buf.data();

  lzma_ret ret = lzma_stream_decoder(&strm, UINT64_MAX, LZMA_CONCATENATED);
  if (ret != LZMA_OK) {
    lzma_end(&strm);
    return absl::UnknownError("lzma_stream_decoder error");
  }

  while (true) {
    if (strm.avail_in == 0) {
      // Read in more data for decompression.
      strm.next_in = in_buf.data();
      const std::size_t read_size =
          std::min(buffer_size, compressed.size() - num_read);
      std::memcpy(in_buf.data(), compressed.data() + num_read, read_size);
      strm.avail_in = read_size;
      num_read += read_size;
    }

    ret = lzma_code(&strm, strm.avail_in ? LZMA_RUN : LZMA_FINISH);

    if (strm.avail_out == 0 || ret != LZMA_OK) {
      // Output buffer is done, write and reset.
      const std::size_t write_size = buffer_size - strm.avail_out;
      append_to_output_fn(out_buf.data(), write_size);
      strm.next_out = out_buf.data();
      strm.avail_out = buffer_size;
    }

    if (ret != LZMA_OK) {
      // Decompression is finished.
      lzma_end(&strm);
      if (ret != LZMA_STREAM_END) {
        return absl::UnknownError(
            "Decompression failed (end of stream not reached)");
      }
      return absl::OkStatus();
    }
  }

  return absl::UnknownError("Decompression failed.");
}

}  // namespace

absl::Status XzDecompress(absl::string_view compressed,
                          std::string* decompressed, std::size_t buffer_size) {
  return XzDecompress(compressed, buffer_size,
                      [decompressed](std::uint8_t* data, std::size_t size) {
                        decompressed->append(reinterpret_cast<char*>(data),
                                             size);
                      });
}

absl::Status XzDecompress(absl::string_view compressed,
                          std::vector<std::uint8_t>* decompressed,
                          std::size_t buffer_size) {
  return XzDecompress(compressed, buffer_size,
                      [decompressed](std::uint8_t* data, std::size_t size) {
                        decompressed->insert(decompressed->end(), data,
                                             data + size);
                      });
}

}  // namespace mecari
