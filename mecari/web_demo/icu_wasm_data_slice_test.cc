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

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/status_matchers.h"
#include "absl/strings/string_view.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "unicode/edits.h"
#ifdef MECARI_EMBED_WASM_ICU_DATA
#include "unicode/udata.h"
#include "unicode/utypes.h"
#endif
#include "mecari/foreign_script/japanese_transliterator.h"
#include "mecari/input_normalization.h"
#include "mecari/web_demo/mecari_web_demo_core.h"
#include "mecari/web_demo/wasm_icu_init.h"

namespace mecari::web_demo {
namespace {

using ::testing::ElementsAre;
using ::testing::Key;

class IcuWasmDataEnvironment : public ::testing::Environment {
 public:
  void SetUp() override { ABSL_ASSERT_OK(EnsureIcuDataInitialized()); }
};

const ::testing::Environment* const kIcuEnv =
    ::testing::AddGlobalTestEnvironment(new IcuWasmDataEnvironment());

#ifdef MECARI_EMBED_WASM_ICU_DATA
TEST(IcuWasmDataSliceTest, DisablesFilesystemFallbackOutsideEmbeddedSlice) {
  (void)kIcuEnv;
  ABSL_ASSERT_OK(EnsureIcuDataInitialized());

  UErrorCode kept_err = U_ZERO_ERROR;
  icu::LocalUDataMemoryPointer kept_nfkc(
      udata_open(/*path=*/nullptr, "nrm", "nfkc", &kept_err));
  EXPECT_TRUE(U_SUCCESS(kept_err)) << u_errorName(kept_err);
  EXPECT_NE(kept_nfkc.getAlias(), nullptr);

  // `unames.icu` is present in full `icudt*.dat` on disk, but stripped from
  // `mecari_icu_wasm_data`. With `UDATA_NO_FILES`, opening it must fail rather
  // than falling back to runfiles on disk.
  UErrorCode stripped_err = U_ZERO_ERROR;
  icu::LocalUDataMemoryPointer stripped_unames(
      udata_open(/*path=*/nullptr, "icu", "unames", &stripped_err));
  EXPECT_TRUE(U_FAILURE(stripped_err));
  EXPECT_EQ(stripped_unames.getAlias(), nullptr);
}
#endif

TEST(IcuWasmDataSliceTest, SupportsStandardAndBrailleInputNormalization) {
  (void)kIcuEnv;
  ABSL_ASSERT_OK(EnsureIcuDataInitialized());

  icu::Edits standard_edits;
  ABSL_ASSERT_OK_AND_ASSIGN(
      const std::string norm_standard,
      NormalizeAndRewrite(NormalizeTextOptions{.for_braille = false},
                          "  ３月１日 ㍿ ① ⅔ ㎡ １ー２ ジャン=マルク  ",
                          &standard_edits));
  EXPECT_EQ(norm_standard, "3月1日 株式会社 1 ⅔ m² 1-2 ジャン・マルク");
  EXPECT_TRUE(static_cast<bool>(standard_edits.hasChanges()));

  icu::Edits braille_edits;
  ABSL_ASSERT_OK_AND_ASSIGN(
      const std::string norm_braille,
      NormalizeAndRewrite(NormalizeTextOptions{.for_braille = true}, "  ①と⅔  ",
                          &braille_edits));
  EXPECT_EQ(norm_braille, "  ①と2⁄3  ");
  EXPECT_TRUE(static_cast<bool>(braille_edits.hasChanges()));
}

TEST(IcuWasmDataSliceTest, SupportsForeignScriptIcuTransliterationRules) {
  (void)kIcuEnv;
  ABSL_ASSERT_OK(EnsureIcuDataInitialized());

  ABSL_ASSERT_OK_AND_ASSIGN(
      std::unique_ptr<JapaneseTransliterator> transliterator,
      JapaneseTransliterator::BuildWithoutData());

  ABSL_ASSERT_OK_AND_ASSIGN(
      (const std::vector<std::pair<std::string, uint8_t>> cyrillic),
      transliterator->Transliterate("Момо", /*diagnostics=*/nullptr));
  EXPECT_THAT(cyrillic, ElementsAre(Key("もも")));

  ABSL_ASSERT_OK_AND_ASSIGN(
      (const std::vector<std::pair<std::string, uint8_t>> greek),
      transliterator->Transliterate("Γάμα", /*diagnostics=*/nullptr));
  EXPECT_THAT(greek, ElementsAre(Key("がま")));

  ABSL_ASSERT_OK_AND_ASSIGN(
      (const std::vector<std::pair<std::string, uint8_t>> accented_latin),
      transliterator->Transliterate("Ōnishi kafé", /*diagnostics=*/nullptr));
  EXPECT_THAT(accented_latin, ElementsAre(Key("おーにし"), Key("かふぇ")));
}

TEST(IcuWasmDataSliceTest, SupportsUnicodeScriptPropertiesForForeignDetection) {
  (void)kIcuEnv;
  ABSL_ASSERT_OK(EnsureIcuDataInitialized());

  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("Google"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("Москва"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("α"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("서울"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("東京"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("ｱｲｳ"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("㍻"));
}

}  // namespace
}  // namespace mecari::web_demo
