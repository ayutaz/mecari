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

#include "mecari/filesystem.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iostream>
#include <istream>
#include <iterator>
#include <memory>
#include <ostream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/status_builder.h"
#include "absl/status/status_macros.h"
#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "gloop/util/gtl/unique_array.h"
#include "google/protobuf/message.h"
#include "subako_nlp/textproto/textproto_parse.h"

namespace mecari {
namespace filesystem {

namespace {

class PosixReadableFile : public ReadableFile {
 public:
  explicit PosixReadableFile(absl::string_view filename, bool is_binary = false)
      : is_(filename == "/dev/stdin"
                ? &std::cin
                : new std::ifstream(std::string(filename),
                                    is_binary ? std::ios::binary | std::ios::in
                                              : std::ios::in)) {
    if (!*is_)
      status_ = absl::StatusBuilder(absl::StatusCode::kNotFound)
                << "\"" << filename << "\": " << strerror(errno);
  }

  ~PosixReadableFile() override {
    if (is_ != &std::cin) delete is_;
  }

  absl::Status status() const override { return status_; }

  bool ReadLine(std::string* line) override {
    return static_cast<bool>(std::getline(*is_, *line));
  }

  bool ReadAll(std::string* contents) override {
    if (is_ == &std::cin) {
      LOG(ERROR) << "ReadAll is not supported for stdin.";
      return false;
    }
    contents->assign(std::istreambuf_iterator<char>(*is_),
                     std::istreambuf_iterator<char>());
    return true;
  }

  bool ReadAll(std::vector<std::uint8_t>* contents) override {
    if (is_ == &std::cin) {
      LOG(ERROR) << "ReadAll is not supported for stdin.";
      return false;
    }
    contents->assign(std::istreambuf_iterator<char>(*is_),
                     std::istreambuf_iterator<char>());
    return true;
  }

 private:
  absl::Status status_;
  std::istream* is_;
};

class PosixWritableFile : public WritableFile {
 public:
  explicit PosixWritableFile(absl::string_view filename, bool is_binary = false)
      : os_(filename == "/dev/stdout"
                ? &std::cout
                : new std::ofstream(std::string(filename),
                                    is_binary ? std::ios::binary | std::ios::out
                                              : std::ios::out)) {
    if (!*os_)
      status_ = absl::StatusBuilder(absl::StatusCode::kPermissionDenied)
                << "\"" << filename << "\": " << strerror(errno);
  }

  ~PosixWritableFile() override {
    if (os_ != &std::cout) delete os_;
  }

  absl::Status status() const override { return status_; }

  bool WriteString(absl::string_view text) override {
    os_->write(text.data(), text.size());
    return os_->good();
  }

  bool Write(const char* str, int len) override {
    os_->write(str, len);
    return os_->good();
  }

  bool WriteLine(absl::string_view text) override {
    return WriteString(text) && WriteString("\n");
  }

 private:
  absl::Status status_;
  std::ostream* os_;
};

using DefaultReadableFile = PosixReadableFile;
using DefaultWritableFile = PosixWritableFile;

class StringReadableFile : public ReadableFile {
 public:
  explicit StringReadableFile(std::string contents)
      : contents_(std::move(contents)), pos_(0) {}

  ~StringReadableFile() override {}

  absl::Status status() const override { return absl::OkStatus(); }

  bool ReadLine(std::string* line) override {
    if (pos_ >= contents_.size()) return false;
    std::size_t line_end = contents_.find('\n', pos_);
    if (line_end != std::string::npos) {
      *line = contents_.substr(pos_, line_end - pos_);
      pos_ = line_end + 1;
    } else {
      *line = contents_.substr(pos_);
      pos_ = contents_.size();
    }
    return true;
  }

  bool ReadAll(std::string* contents) override {
    if (pos_ >= contents_.size()) return false;
    *contents = std::move(contents_);
    pos_ = contents_.size();
    return true;
  }

  bool ReadAll(std::vector<std::uint8_t>* contents) override {
    if (pos_ >= contents_.size()) return false;
    contents->assign(contents_.begin(), contents_.end());
    pos_ = contents_.size();
    contents_ = {};
    return true;
  }

 private:
  std::string contents_;
  std::size_t pos_;
};

}  // namespace

std::unique_ptr<ReadableFile> NewReadableFile(absl::string_view filename,
                                              bool is_binary) {
  return std::make_unique<DefaultReadableFile>(filename, is_binary);
}

std::unique_ptr<WritableFile> NewWritableFile(absl::string_view filename,
                                              bool is_binary) {
  return std::make_unique<DefaultWritableFile>(filename, is_binary);
}

absl::StatusOr<std::unique_ptr<ReadableFile>> NewReadableFileAsStatusOr(
    absl::string_view filename, bool is_binary) {
  auto fs = NewReadableFile(filename, is_binary);
  ABSL_RETURN_IF_ERROR(fs->status());
  return fs;
}

absl::StatusOr<std::unique_ptr<WritableFile>> NewWritableFileAsStatusOr(
    absl::string_view filename, bool is_binary) {
  auto fs = NewWritableFile(filename, is_binary);
  ABSL_RETURN_IF_ERROR(fs->status());
  return fs;
}

std::unique_ptr<ReadableFile> ReadableFileFromString(std::string contents) {
  return std::make_unique<StringReadableFile>(std::move(contents));
}

namespace {

absl::string_view GetUserHome() {
  static const absl::string_view kUserHome =
      absl::NullSafeStringView(std::getenv("HOME"));
  return kUserHome;
}

}  // namespace

absl::StatusOr<std::string> ExpandUserHome(absl::string_view path) {
  if (!absl::StartsWith(path, "~/")) return std::string(path);
  const absl::string_view home = GetUserHome();
  if (home.empty())
    return absl::FailedPreconditionError(
        "Cannot resolve the user's $HOME directory");
  return absl::StrCat(home, path.substr(1));
}

absl::StatusOr<std::vector<std::string>> Match(absl::string_view pattern) {
  // TODO: Implement file glob.
  return std::vector<std::string>{{std::string(pattern)}};
}

absl::Status GetContents(absl::string_view filename, std::string* str,
                         bool is_binary) {
  ABSL_ASSIGN_OR_RETURN(auto fs,
                        NewReadableFileAsStatusOr(filename, is_binary));
  if (!fs->ReadAll(str)) return absl::InternalError("ReadAll failed.");
  return absl::OkStatus();
}

absl::Status GetContents(absl::string_view filename,
                         std::vector<std::uint8_t>* contents) {
  ABSL_ASSIGN_OR_RETURN(
      auto fs, NewReadableFileAsStatusOr(filename, /*is_binary=*/true));
  if (!fs->ReadAll(contents)) return absl::InternalError("ReadAll failed.");
  return absl::OkStatus();
}

absl::StatusOr<std::string> GetContents(absl::string_view filename,
                                        bool is_binary) {
  std::string result;
  ABSL_RETURN_IF_ERROR(GetContents(filename, &result, is_binary));
  return result;
}

absl::StatusOr<std::vector<std::uint8_t>> GetBinaryContents(
    absl::string_view filename) {
  std::vector<std::uint8_t> result;
  ABSL_RETURN_IF_ERROR(GetContents(filename, &result));
  return result;
}

absl::Status SetContents(absl::string_view filename, absl::string_view str,
                         bool is_binary) {
  ABSL_ASSIGN_OR_RETURN(auto fs,
                        NewWritableFileAsStatusOr(filename, is_binary));
  if (!fs->WriteString(str)) return absl::InternalError("WriteString failed.");
  return absl::OkStatus();
}

absl::Status SetContents(absl::string_view filename,
                         absl::Span<const std::uint8_t> contents) {
  ABSL_ASSIGN_OR_RETURN(
      auto fs, NewWritableFileAsStatusOr(filename, /*is_binary=*/true));
  if (!fs->Write(contents)) return absl::InternalError("Write failed.");
  return absl::OkStatus();
}

absl::Status GetTextProto(absl::string_view filename,
                          google::protobuf::Message* proto) {
  std::string contents;
  ABSL_RETURN_IF_ERROR(GetContents(filename, &contents));
  ABSL_RETURN_IF_ERROR(subako_nlp::ParseProtoTextFormat(contents, proto))
      << "in file '" << filename << "'";
  return absl::OkStatus();
}

absl::Status GetBinaryProto(absl::string_view filename,
                            google::protobuf::Message* proto) {
  std::string contents;
  ABSL_RETURN_IF_ERROR(GetContents(filename, &contents, /*is_binary=*/true));
  if (!proto->ParseFromString(contents)) {
    return absl::FailedPreconditionError(absl::StrCat(
        "Could not parse file contents of ", filename,
        " as wire-format protobuf of type ", proto->GetTypeName()));
  }
  if (!proto->IsInitialized()) {
    return absl::FailedPreconditionError(absl::StrCat(
        "Could not parse file contents of ", filename,
        ", result uninitialized: ", proto->InitializationErrorString()));
  }
  return absl::OkStatus();
}

namespace {

std::pair<absl::string_view, absl::string_view> SplitPath(
    absl::string_view path) {
  const auto pos = path.find_last_of('/');

  // Handle the case with no '/' in 'path'.
  if (pos == absl::string_view::npos)
    return std::make_pair(path.substr(0, 0), path);

  // Handle the case with a single leading '/' in 'path'.
  if (pos == 0)
    return std::make_pair(path.substr(0, 1), absl::ClippedSubstr(path, 1));

  return std::make_pair(path.substr(0, pos),
                        absl::ClippedSubstr(path, pos + 1));
}

// Return the parts of the basename of path, split on the final ".".
// If there is no "." in the basename or "." is the final character in the
// basename, the second value will be empty.
std::pair<absl::string_view, absl::string_view> SplitBasename(
    absl::string_view path) {
  path = Basename(path);
  const auto pos = path.find_last_of('.');
  if (pos == absl::string_view::npos)
    return std::make_pair(path, absl::ClippedSubstr(path, path.size(), 0));
  return std::make_pair(path.substr(0, pos),
                        absl::ClippedSubstr(path, pos + 1));
}

}  // namespace

absl::string_view Dirname(absl::string_view path) {
  return SplitPath(path).first;
}

absl::string_view Basename(absl::string_view path) {
  return SplitPath(path).second;
}

absl::string_view Stem(absl::string_view path) {
  return SplitBasename(path).first;
}

absl::string_view Extension(absl::string_view path) {
  return SplitBasename(path).second;
}

absl::Status RecursivelyCreateDir(absl::string_view path) {
  std::error_code error;
  std::filesystem::create_directories({path.begin(), path.end()}, error);
  if (error) {
    return absl::InternalError(absl::StrCat(
        "std::filesystem::create_directories failed: ", error.message()));
  }
  return absl::OkStatus();
}

absl::StatusOr<bool> Exists(absl::string_view path) {
  std::error_code error;
  const bool result =
      std::filesystem::exists({path.begin(), path.end()}, error);
  if (error)
    return absl::InternalError(
        absl::StrCat("std::filesystem::exists failed: ", error.message()));
  return result;
}

absl::Status Delete(absl::string_view path) {
  std::error_code error;
  std::filesystem::remove({path.begin(), path.end()}, error);
  if (error)
    return absl::InternalError(
        absl::StrCat("std::filesystem::remove failed: ", error.message()));
  return absl::OkStatus();
}

}  // namespace filesystem
}  // namespace mecari
