// Copyright 2026 Google LLC.
// Modified 2026 by The Mecari Keihan fork contributors.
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

#include "mecari/web_demo/mecari_web_demo_core.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/log/check.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "flatbuffers/buffer.h"
#include "flatbuffers/flatbuffer_builder.h"
#include "flatbuffers/vector.h"
#include "gloop/util/coding/elias_fano/coding.h"
#include "gloop/util/coding/elias_fano/options.h"
#include "gloop/util/task/status_matchers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "lzma.h"
#include "mecari/filesystem.h"
#include "mecari/input_normalization.h"
#include "mecari/japanese_lattice_mecari.h"
#include "mecari/japanese_model_linear.lite.fbs.h"
#include "mecari/japanese_model_linear_pron_only.lite.fbs.h"
#include "mecari/japanese_node_mecari.h"
#include "mecari/pron_converter/pron_aligner_data.h"
#include "mecari/pron_converter/pron_aligner_data.lite.fbs.h"
#include "mecari/testing/get_runfiles_dir.h"
#include "mecari/util.h"
#include "protobuf-matchers/protocol-buffer-matchers.h"
#include "unicode/edits.h"
#include "unicode/utypes.h"

namespace mecari::web_demo {
namespace {

using ::absl_testing::StatusIs;
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Not;

std::string XzCompressForTest(absl::string_view input) {
  std::string out(lzma_stream_buffer_bound(input.size()), '\0');
  size_t out_pos = 0;
  const lzma_ret ret = lzma_easy_buffer_encode(
      /*preset=*/1, LZMA_CHECK_CRC64, /*allocator=*/nullptr,
      reinterpret_cast<const uint8_t*>(input.data()), input.size(),
      reinterpret_cast<uint8_t*>(out.data()), &out_pos, out.size());
  EXPECT_EQ(ret, LZMA_OK);
  out.resize(out_pos);
  return out;
}

std::string MakeTestPronAlignerFlatBufferBytes() {
  const std::vector<std::pair<absl::string_view, absl::string_view>> kPairs = {
      {"晴", "は"},   {"れ", "れ"},   {"レ", "れ"},     {"は", "わ"},
      {"ビ", "び"},   {"ー", "ー"},   {"ル", "る"},     {"平", "へい"},
      {"成", "せい"}, {"株", "かぶ"}, {"式", "しき"},   {"会", "がい"},
      {"社", "しゃ"}, {"キ", "き"},   {"ロ", "ろ"},     {"ア", "あ"},
      {"イ", "い"},   {"ウ", "う"},   {"神", "かみ"},   {"さ", "さ"},
      {"ま", "ま"},   {"東", "とう"}, {"京", "きょう"}, {"有", "ゆう"},
      {"機", "き"},   {"E", "いー"},  {"L", "える"},    {"G", "じー"},
      {"パ", "ぱ"},   {"ン", "ん"},   {"行", "い"},     {"く", "く"},
      {"A", "えー"},  {"案", "あん"},
  };
  std::vector<uint64_t> fps;
  fps.reserve(kPairs.size());
  for (const auto& [surface, pron] : kPairs) {
    fps.push_back(
        japanese_pron_aligner::PronAlignerData::Fingerprint(surface, pron));
  }
  absl::c_sort(fps);
  fps.erase(std::unique(fps.begin(), fps.end()), fps.end());

  elias_fano::Encoder2 encoder(static_cast<elias_fano::Options::Index>(
      elias_fano::Options::ZEROS | elias_fano::Options::ONES));
  for (const uint64_t fp : fps) {
    CHECK(encoder.Append(fp));
  }
  const absl::string_view encoded_fps = encoder.Finalize();

  flatbuffers::FlatBufferBuilder fbb;
  fbb.ForceVectorAlignment(encoded_fps.size(), sizeof(uint8_t), 8);
  const flatbuffers::Offset<flatbuffers::Vector<uint8_t>> fb_fps =
      fbb.CreateVector(reinterpret_cast<const uint8_t*>(encoded_fps.data()),
                       encoded_fps.size());
  const flatbuffers::Offset<flatbuffers::Vector<uint16_t>> fb_costs =
      fbb.CreateVector<uint16_t>(fps.size(), [](size_t) { return 0; });
  fbb.Finish(
      japanese_pron_aligner::CreatePronAlignerDataFbs(fbb, fb_fps, fb_costs));
  return std::string(reinterpret_cast<const char*>(fbb.GetBufferPointer()),
                     fbb.GetSize());
}

TEST(StreamingXzDecompressorTest, DecompressesMultiChunkStream) {
  std::string payload;
  for (int i = 0; i < 1000; ++i) {
    payload += "３月１日は日曜日で祝日晴れの日でした\n";
  }
  const std::string compressed = XzCompressForTest(payload);
  ASSERT_THAT(compressed, Not(IsEmpty()));

  StreamingXzDecompressor decompressor;
  for (size_t offset = 0; offset < compressed.size(); offset += 37) {
    ABSL_ASSERT_OK(decompressor.FeedChunk(
        absl::string_view(compressed).substr(offset, 37)));
  }
  ABSL_ASSERT_OK_AND_ASSIGN(std::unique_ptr<std::string> decompressed,
                            decompressor.Finish());
  ASSERT_NE(decompressed, nullptr);
  EXPECT_EQ(*decompressed, payload);
  EXPECT_EQ(decompressor.compressed_bytes_fed(), compressed.size());
}

TEST(StreamingXzDecompressorTest, RejectsCorruptDataAndEnforcesMaxSize) {
  {
    StreamingXzDecompressor decompressor;
    EXPECT_THAT(decompressor.FeedChunk("not-an-xz-stream"),
                StatusIs(absl::StatusCode::kInvalidArgument));
  }
  {
    const std::string compressed = XzCompressForTest(std::string(4096, 'A'));
    StreamingXzDecompressor small_cap_decompressor(
        /*max_decompressed_bytes=*/64);
    const absl::Status feed_status =
        small_cap_decompressor.FeedChunk(compressed);
    if (feed_status.ok()) {
      EXPECT_THAT(small_cap_decompressor.Finish(),
                  StatusIs(absl::StatusCode::kResourceExhausted));
    } else {
      EXPECT_THAT(feed_status, StatusIs(absl::StatusCode::kResourceExhausted));
    }
  }
}

TEST(StreamingXzDecompressorTest,
     HandlesSingleChunkEndAndRejectsTrailingOrConcatenatedBytes) {
  const std::string payload = "単一チャンクXZテスト";
  const std::string compressed = XzCompressForTest(payload);
  ASSERT_THAT(compressed, Not(IsEmpty()));

  // Single-chunk FeedChunk reaches LZMA_STREAM_END before Finish() is called.
  {
    StreamingXzDecompressor decompressor;
    ABSL_ASSERT_OK(decompressor.FeedChunk(compressed));
    ABSL_ASSERT_OK_AND_ASSIGN(std::unique_ptr<std::string> decompressed,
                              decompressor.Finish());
    ASSERT_NE(decompressed, nullptr);
    EXPECT_EQ(*decompressed, payload);
  }

  // Trailing bytes in the same chunk must be rejected.
  {
    StreamingXzDecompressor decompressor;
    EXPECT_THAT(decompressor.FeedChunk(absl::StrCat(compressed, "trailing")),
                StatusIs(absl::StatusCode::kInvalidArgument));
  }

  // Trailing bytes fed in a subsequent chunk after LZMA_STREAM_END must be
  // rejected, including concatenated XZ streams.
  {
    StreamingXzDecompressor decompressor;
    ABSL_ASSERT_OK(decompressor.FeedChunk(compressed));
    EXPECT_THAT(decompressor.FeedChunk("trailing"),
                StatusIs(absl::StatusCode::kInvalidArgument));
  }
  {
    StreamingXzDecompressor decompressor;
    EXPECT_THAT(decompressor.FeedChunk(absl::StrCat(compressed, compressed)),
                StatusIs(absl::StatusCode::kInvalidArgument));
  }
}

TEST(MecariWebDemoEngineTest, LoadsPronAlignerAndAlignsKanjiAndOkurigana) {
  MecariWebDemoEngine engine;
  EXPECT_FALSE(engine.HasPronAligner());
  EXPECT_THAT(engine.AlignPronunciation("晴れ", "はれ", {}),
              StatusIs(absl::StatusCode::kFailedPrecondition));

  ABSL_ASSERT_OK(
      engine.LoadPronAlignerBytes(MakeTestPronAlignerFlatBufferBytes()));
  EXPECT_TRUE(engine.HasPronAligner());

  ABSL_ASSERT_OK_AND_ASSIGN(
      const std::vector<WebDemoAlignedSpan> spans,
      engine.AlignPronunciation("晴れ", "はれ",
                                WebDemoPronCompareOptions{
                                    .mode = WebDemoPronCompareMode::kStrict,
                                }));
  ASSERT_EQ(spans.size(), 2u);
  EXPECT_EQ(spans[0].text, "晴");
  EXPECT_EQ(spans[0].pronunciation, "は");
  EXPECT_FALSE(spans[0].is_trivial);
  EXPECT_EQ(spans[1].text, "れ");
  EXPECT_EQ(spans[1].pronunciation, "れ");
  EXPECT_TRUE(spans[1].is_trivial);
}

TEST(MecariWebDemoEngineTest, CustomAndFuzzyPronComparisonModesWork) {
  MecariWebDemoEngine engine;
  ABSL_ASSERT_OK(
      engine.LoadPronAlignerBytes(MakeTestPronAlignerFlatBufferBytes()));

  ABSL_ASSERT_OK_AND_ASSIGN(
      const std::vector<WebDemoAlignedSpan> strict_ha,
      engine.AlignPronunciation(
          "は", "わ",
          WebDemoPronCompareOptions{.mode = WebDemoPronCompareMode::kStrict}));
  ASSERT_EQ(strict_ha.size(), 1u);
  EXPECT_FALSE(strict_ha[0].is_trivial);

  ABSL_ASSERT_OK_AND_ASSIGN(
      const std::vector<WebDemoAlignedSpan> custom_ha,
      engine.AlignPronunciation("は", "わ",
                                WebDemoPronCompareOptions{
                                    .mode = WebDemoPronCompareMode::kCustom,
                                    .ha_eq_wa = true,
                                }));
  ASSERT_EQ(custom_ha.size(), 1u);
  EXPECT_TRUE(custom_ha[0].is_trivial);

  ABSL_ASSERT_OK_AND_ASSIGN(
      const std::vector<WebDemoAlignedSpan> fuzzy_spans,
      engine.AlignPronunciation(
          "ビール", "びーる",
          WebDemoPronCompareOptions{.mode = WebDemoPronCompareMode::kFuzzy}));
  ASSERT_FALSE(fuzzy_spans.empty());
  for (const auto& span : fuzzy_spans) {
    EXPECT_TRUE(span.is_trivial);
  }
}

TEST(MecariWebDemoEngineTest, RejectsInvalidPronAlignerAndModelBuffers) {
  MecariWebDemoEngine engine;
  EXPECT_THAT(engine.LoadPronAlignerBytes("short"),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(engine.LoadPronAlignerBytes(std::string(64, '\xFF')),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(engine.LoadModelBytes("bad_model", "not_a_flatbuffer"),
              StatusIs(absl::StatusCode::kInvalidArgument));

  // Corrupted buffers carrying valid "MJLL" / "MJL0" identifiers at offset 4
  // with out-of-bounds root offsets must be rejected by flatbuffers::Verifier.
  for (const char* id :
       {JapaneseAnalyzerWithLinearNodeAndAccentScorerDataIdentifier(),
        JapaneseAnalyzerWithLinearNodeScorerDataIdentifier()}) {
    std::string corrupt_header(32, '\xFF');
    corrupt_header.replace(4, 4, id, 4);
    EXPECT_THAT(engine.LoadModelBytes("corrupt_header", corrupt_header),
                StatusIs(absl::StatusCode::kInvalidArgument));
  }

  // Valid outer FlatBuffers with missing required sub-tables or corrupted
  // nested FlatBuffers must also be rejected cleanly.
  {
    flatbuffers::FlatBufferBuilder fbb;
    const auto empty_root =
        CreateJapaneseAnalyzerWithLinearNodeAndAccentScorerData(fbb);
    FinishJapaneseAnalyzerWithLinearNodeAndAccentScorerDataBuffer(fbb,
                                                                  empty_root);
    const absl::string_view empty_bytes(
        reinterpret_cast<const char*>(fbb.GetBufferPointer()), fbb.GetSize());
    EXPECT_THAT(engine.LoadModelBytes("empty_mjll", empty_bytes),
                StatusIs(absl::StatusCode::kInvalidArgument));
  }
  {
    flatbuffers::FlatBufferBuilder fbb;
    const uint8_t bad_nested[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    const auto bad_vec = fbb.CreateVector(bad_nested, sizeof(bad_nested));
    const auto root =
        CreateJapaneseAnalyzerWithLinearNodeScorerData(fbb, bad_vec, bad_vec);
    FinishJapaneseAnalyzerWithLinearNodeScorerDataBuffer(fbb, root);
    const absl::string_view bad_nested_bytes(
        reinterpret_cast<const char*>(fbb.GetBufferPointer()), fbb.GetSize());
    EXPECT_THAT(engine.LoadModelBytes("bad_nested_mjl0", bad_nested_bytes),
                StatusIs(absl::StatusCode::kInvalidArgument));
  }

  EXPECT_THAT(engine.Analyze("missing_model", "テスト"),
              StatusIs(absl::StatusCode::kNotFound));
}

TEST(MecariWebDemoEngineTest, MoraAndSpecialPronHelpersMatchExpectedBehavior) {
  EXPECT_THAT(MecariWebDemoEngine::SplitIntoMorasForRuby("きょうと"),
              ElementsAre("きょ", "う", "と"));
  EXPECT_THAT(MecariWebDemoEngine::SplitIntoMorasForRuby("グーグル"),
              ElementsAre("グ", "ー", "グ", "ル"));
  EXPECT_THAT(MecariWebDemoEngine::SplitIntoMorasForRuby("シェイク"),
              ElementsAre("シェ", "イ", "ク"));
  EXPECT_EQ(MecariWebDemoEngine::CountMoras("きょうと"), 3u);
  EXPECT_EQ(MecariWebDemoEngine::CountMoras("びーる"), 3u);
  EXPECT_EQ(MecariWebDemoEngine::CountMoras("グーグル"), 4u);
  EXPECT_TRUE(MecariWebDemoEngine::IsSpecialPronunciation("sil-s"));
  EXPECT_TRUE(MecariWebDemoEngine::IsSpecialPronunciation("∅"));
  EXPECT_TRUE(MecariWebDemoEngine::IsSpecialPronunciation("*"));
  EXPECT_FALSE(MecariWebDemoEngine::IsSpecialPronunciation("にちようび"));
}

TEST(MecariWebDemoEngineTest, ForeignScriptAndKatakanaHelpersWork) {
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("Google"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("Ｇｏｏｇｌｅ"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("Wi-Fi"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("L'Innocent"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("C++"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("Москва"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("α"));
  EXPECT_TRUE(MecariWebDemoEngine::IsForeignScript("서울"));

  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript(""));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("東京"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("は"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("ビール"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("ｱｲｳ"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("ビｰﾙ"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("ー"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("ｰ"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("Tシャツ"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("X線"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("123"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("Ⅲ"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("㎡"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("㎞"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("㍻"));
  EXPECT_FALSE(MecariWebDemoEngine::IsForeignScript("㈱"));

  EXPECT_EQ(MecariWebDemoEngine::ToKatakana("ぐーぐる"), "グーグル");
  EXPECT_EQ(MecariWebDemoEngine::ToKatakana("しぇいくすぴあ"),
            "シェイクスピア");
  EXPECT_EQ(MecariWebDemoEngine::ToKatakana("てぃー"), "ティー");
}

TEST(MecariWebDemoEngineTest, DefaultExampleInputProducesNormalizationEdits) {
  constexpr absl::string_view kDefaultInput =
      "３月１日は日曜日で祝日晴れの日でした";
  icu::Edits edits;
  ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                            NormalizeAndRewrite(kDefaultInput, &edits));
  EXPECT_EQ(normalized, "3月1日は日曜日で祝日晴れの日でした");
  EXPECT_TRUE(static_cast<bool>(edits.hasChanges()));

  icu::Edits::Iterator it = edits.getFineChangesIterator();
  UErrorCode err = U_ZERO_ERROR;
  ASSERT_TRUE(static_cast<bool>(it.next(err)));
  ASSERT_EQ(err, U_ZERO_ERROR);
  EXPECT_EQ(kDefaultInput.substr(it.sourceIndex(), it.oldLength()), "３");
  EXPECT_EQ(absl::string_view(normalized)
                .substr(it.destinationIndex(), it.newLength()),
            "3");
  ASSERT_TRUE(static_cast<bool>(it.next(err)));
  ASSERT_EQ(err, U_ZERO_ERROR);
  EXPECT_EQ(kDefaultInput.substr(it.sourceIndex(), it.oldLength()), "１");
  EXPECT_EQ(absl::string_view(normalized)
                .substr(it.destinationIndex(), it.newLength()),
            "1");
  EXPECT_FALSE(static_cast<bool>(it.next(err)));
}

std::string ReconstructOriginalText(const WebDemoExtractedTokens& extracted) {
  std::string out;
  for (const WebDemoToken& token : extracted.tokens) {
    absl::StrAppend(&out, token.leading_whitespace, token.surface);
  }
  absl::StrAppend(&out, extracted.trailing_whitespace);
  return out;
}

TEST(MecariWebDemoOriginalTextMappingTest,
     PreservesLeadingAndTrailingDeletedWhitespaceWithoutSwallowingIntoToken) {
  constexpr absl::string_view kRawInput = " １ー２ ";
  icu::Edits edits;
  ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                            NormalizeAndRewrite(kRawInput, &edits));
  ASSERT_EQ(normalized, "1-2");

  JapaneseLatticeMecari lattice;
  ABSL_ASSERT_OK(
      lattice.SetText(mecari_util::StripTrailingWhitespace(normalized)));
  JapaneseNodeMecari* node = lattice.Insert(0, 3);
  node->subnodes.emplace_back("いちたいに", absl::Span<uint8_t>{}, nullptr);

  ABSL_ASSERT_OK_AND_ASSIGN(const WebDemoExtractedTokens extracted,
                            ExtractTokensFromMecariLattice(
                                kRawInput, normalized, edits, lattice, {node}));
  ASSERT_EQ(extracted.tokens.size(), 1u);
  EXPECT_EQ(extracted.tokens[0].leading_whitespace, " ");
  EXPECT_EQ(extracted.tokens[0].surface, "１ー２");
  EXPECT_EQ(extracted.tokens[0].normalized_surface, "1-2");
  EXPECT_EQ(extracted.trailing_whitespace, " ");
  EXPECT_EQ(ReconstructOriginalText(extracted), kRawInput);
}

TEST(MecariWebDemoOriginalTextMappingTest,
     MergesConsecutiveNodesAndAlignedSpansInsideSingleMultiCharChangeEdit) {
  MecariWebDemoEngine engine;
  ABSL_ASSERT_OK(
      engine.LoadPronAlignerBytes(MakeTestPronAlignerFlatBufferBytes()));

  // Case A: "㍻" -> "平成" (1 lattice node, 2 aligned spans "平"+"成" inside 1
  // indivisible icu::Edits change edit).
  {
    constexpr absl::string_view kRawHeisei = "㍻";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawHeisei, &edits));
    ASSERT_EQ(normalized, "平成");

    JapaneseLatticeMecari lattice;
    ABSL_ASSERT_OK(lattice.SetText(normalized));
    JapaneseNodeMecari* node = lattice.Insert(0, 2);
    node->subnodes.emplace_back("へいせい", absl::Span<uint8_t>{}, nullptr);

    ABSL_ASSERT_OK_AND_ASSIGN(
        const WebDemoExtractedTokens extracted,
        ExtractTokensFromMecariLattice(kRawHeisei, normalized, edits, lattice,
                                       {node}));
    ASSERT_EQ(extracted.tokens.size(), 1u);
    EXPECT_EQ(extracted.tokens[0].surface, "㍻");

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> spans,
        engine.AlignTokenPronunciation(
            kRawHeisei, edits, extracted.tokens[0].orig_byte_begin,
            extracted.tokens[0].orig_byte_end,
            extracted.tokens[0].normalized_surface,
            extracted.tokens[0].norm_byte_begin, "へいせい",
            WebDemoPronCompareOptions{.mode =
                                          WebDemoPronCompareMode::kStrict}));
    ASSERT_EQ(spans.size(), 1u);
    EXPECT_EQ(spans[0].text, "㍻");
    EXPECT_EQ(spans[0].pronunciation, "へいせい");
    EXPECT_FALSE(spans[0].is_trivial);
  }

  // Case B: "㍿" (U+337F) -> "株式会社" split across 2 consecutive lattice
  // nodes
  // ("株式" + "会社") inside a single icu::Edits change edit, plus "㈱"
  // (U+3231)
  // -> "(株)" split across 3 lattice nodes.
  {
    constexpr absl::string_view kRawCorp = "㍿";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawCorp, &edits));
    ASSERT_EQ(normalized, "株式会社");

    JapaneseLatticeMecari lattice;
    ABSL_ASSERT_OK(lattice.SetText(normalized));
    JapaneseNodeMecari* n0 = lattice.Insert(0, 2);
    n0->subnodes.emplace_back("かぶしき", absl::Span<uint8_t>{}, nullptr);
    JapaneseNodeMecari* n1 = lattice.Insert(2, 4);
    n1->subnodes.emplace_back("がいしゃ", absl::Span<uint8_t>{}, nullptr);

    ABSL_ASSERT_OK_AND_ASSIGN(
        const WebDemoExtractedTokens extracted,
        ExtractTokensFromMecariLattice(kRawCorp, normalized, edits, lattice,
                                       {n0, n1}));
    ASSERT_EQ(extracted.tokens.size(), 1u);
    EXPECT_EQ(extracted.tokens[0].surface, "㍿");
    EXPECT_EQ(extracted.tokens[0].normalized_surface, "株式会社");
    ASSERT_EQ(extracted.tokens[0].pron_parts.size(), 2u);
    EXPECT_EQ(extracted.tokens[0].pron_parts[0].pronunciation, "かぶしき");
    EXPECT_EQ(extracted.tokens[0].pron_parts[1].pronunciation, "がいしゃ");
    EXPECT_EQ(ReconstructOriginalText(extracted), kRawCorp);

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> spans,
        engine.AlignTokenPronunciation(
            kRawCorp, edits, extracted.tokens[0].orig_byte_begin,
            extracted.tokens[0].orig_byte_end,
            extracted.tokens[0].normalized_surface,
            extracted.tokens[0].norm_byte_begin, "かぶしきがいしゃ",
            WebDemoPronCompareOptions{.mode =
                                          WebDemoPronCompareMode::kStrict}));
    ASSERT_EQ(spans.size(), 1u);
    EXPECT_EQ(spans[0].text, "㍿");
    EXPECT_EQ(spans[0].pronunciation, "かぶしきがいしゃ");
    EXPECT_FALSE(spans[0].is_trivial);
  }
  {
    constexpr absl::string_view kRawParenKabu = "㈱";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawParenKabu, &edits));
    ASSERT_EQ(normalized, "(株)");

    JapaneseLatticeMecari lattice;
    ABSL_ASSERT_OK(lattice.SetText(normalized));
    JapaneseNodeMecari* n0 = lattice.Insert(0, 1);
    n0->subnodes.emplace_back("かっこ", absl::Span<uint8_t>{}, nullptr);
    JapaneseNodeMecari* n1 = lattice.Insert(1, 2);
    n1->subnodes.emplace_back("かぶ", absl::Span<uint8_t>{}, nullptr);
    JapaneseNodeMecari* n2 = lattice.Insert(2, 3);
    n2->subnodes.emplace_back("とじ", absl::Span<uint8_t>{}, nullptr);

    ABSL_ASSERT_OK_AND_ASSIGN(
        const WebDemoExtractedTokens extracted,
        ExtractTokensFromMecariLattice(kRawParenKabu, normalized, edits,
                                       lattice, {n0, n1, n2}));
    ASSERT_EQ(extracted.tokens.size(), 1u);
    EXPECT_EQ(extracted.tokens[0].surface, "㈱");
    EXPECT_EQ(extracted.tokens[0].normalized_surface, "(株)");
    ASSERT_EQ(extracted.tokens[0].pron_parts.size(), 3u);
    EXPECT_EQ(ReconstructOriginalText(extracted), kRawParenKabu);
  }
}

TEST(MecariWebDemoOriginalTextMappingTest,
     DetectsTrivialSpansOnNormalizedSurfaceAndPreservesNonTrivialMixedEdits) {
  MecariWebDemoEngine engine;
  ABSL_ASSERT_OK(
      engine.LoadPronAlignerBytes(MakeTestPronAlignerFlatBufferBytes()));

  // "㌔" normalizes to "キロ", where both aligned sub-spans ("キ", "ロ") are
  // trivial on normalized text and merge onto original "㌔" with
  // `is_trivial = true && true = true`.
  for (const WebDemoPronCompareMode mode :
       {WebDemoPronCompareMode::kStrict, WebDemoPronCompareMode::kFuzzy,
        WebDemoPronCompareMode::kCustom}) {
    constexpr absl::string_view kRawKiro = "㌔";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawKiro, &edits));
    ASSERT_EQ(normalized, "キロ");

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> spans,
        engine.AlignTokenPronunciation(
            kRawKiro, edits, /*orig_byte_begin=*/0, kRawKiro.size(), normalized,
            /*norm_byte_begin=*/0, "きろ",
            WebDemoPronCompareOptions{.mode = mode}));
    ASSERT_EQ(spans.size(), 1u);
    EXPECT_EQ(spans[0].text, "㌔");
    EXPECT_EQ(spans[0].pronunciation, "きろ");
    EXPECT_TRUE(spans[0].is_trivial);
  }

  // Halfwidth katakana "ｱｲｳ" normalizes 1-to-1 to "アイウ", where each kana is
  // trivial on normalized text while mapping back to its halfwidth original.
  for (const WebDemoPronCompareMode mode :
       {WebDemoPronCompareMode::kStrict, WebDemoPronCompareMode::kFuzzy}) {
    constexpr absl::string_view kRawHalfwidth = "ｱｲｳ";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawHalfwidth, &edits));
    ASSERT_EQ(normalized, "アイウ");

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> spans,
        engine.AlignTokenPronunciation(
            kRawHalfwidth, edits, /*orig_byte_begin=*/0, kRawHalfwidth.size(),
            normalized, /*norm_byte_begin=*/0, "あいう",
            WebDemoPronCompareOptions{.mode = mode}));
    ASSERT_EQ(spans.size(), 3u);
    EXPECT_EQ(spans[0].text, "ｱ");
    EXPECT_EQ(spans[0].pronunciation, "あ");
    EXPECT_TRUE(spans[0].is_trivial);
    EXPECT_EQ(spans[1].text, "ｲ");
    EXPECT_EQ(spans[1].pronunciation, "い");
    EXPECT_TRUE(spans[1].is_trivial);
    EXPECT_EQ(spans[2].text, "ｳ");
    EXPECT_EQ(spans[2].pronunciation, "う");
    EXPECT_TRUE(spans[2].is_trivial);
  }

  // Okurigana & mixed-width mapping:
  // - "晴ﾚ" (-> "晴レ"): kanji "晴" is non-trivial while halfwidth okurigana
  //   "ﾚ" (-> "レ") is trivial on normalized text.
  // - "ビｰﾙ" (-> "ビール"): all three kana/choonpu characters are trivial on
  //   normalized text while preserving original characters.
  // - "神さま" (-> "神さま"): compatibility kanji "神" (U+FA19) is non-trivial
  //   while unchanged hiragana "さ", "ま" are trivial.
  {
    constexpr absl::string_view kRawHareHalf = "晴ﾚ";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawHareHalf, &edits));
    ASSERT_EQ(normalized, "晴レ");

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> spans,
        engine.AlignTokenPronunciation(
            kRawHareHalf, edits, /*orig_byte_begin=*/0, kRawHareHalf.size(),
            normalized, /*norm_byte_begin=*/0, "はれ",
            WebDemoPronCompareOptions{.mode =
                                          WebDemoPronCompareMode::kStrict}));
    ASSERT_EQ(spans.size(), 2u);
    EXPECT_EQ(spans[0].text, "晴");
    EXPECT_EQ(spans[0].pronunciation, "は");
    EXPECT_FALSE(spans[0].is_trivial);
    EXPECT_EQ(spans[1].text, "ﾚ");
    EXPECT_EQ(spans[1].pronunciation, "れ");
    EXPECT_TRUE(spans[1].is_trivial);
  }
  {
    constexpr absl::string_view kRawMixedBeer = "ビｰﾙ";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawMixedBeer, &edits));
    ASSERT_EQ(normalized, "ビール");

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> spans,
        engine.AlignTokenPronunciation(
            kRawMixedBeer, edits, /*orig_byte_begin=*/0, kRawMixedBeer.size(),
            normalized, /*norm_byte_begin=*/0, "びーる",
            WebDemoPronCompareOptions{.mode =
                                          WebDemoPronCompareMode::kStrict}));
    ASSERT_EQ(spans.size(), 3u);
    EXPECT_EQ(spans[0].text, "ビ");
    EXPECT_EQ(spans[0].pronunciation, "び");
    EXPECT_TRUE(spans[0].is_trivial);
    EXPECT_EQ(spans[1].text, "ｰ");
    EXPECT_EQ(spans[1].pronunciation, "ー");
    EXPECT_TRUE(spans[1].is_trivial);
    EXPECT_EQ(spans[2].text, "ﾙ");
    EXPECT_EQ(spans[2].pronunciation, "る");
    EXPECT_TRUE(spans[2].is_trivial);
  }
  {
    constexpr absl::string_view kRawKamiSama = "神さま";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawKamiSama, &edits));
    ASSERT_EQ(normalized, "神さま");

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> spans,
        engine.AlignTokenPronunciation(
            kRawKamiSama, edits, /*orig_byte_begin=*/0, kRawKamiSama.size(),
            normalized, /*norm_byte_begin=*/0, "かみさま",
            WebDemoPronCompareOptions{.mode =
                                          WebDemoPronCompareMode::kStrict}));
    ASSERT_EQ(spans.size(), 3u);
    EXPECT_EQ(spans[0].text, "神");
    EXPECT_EQ(spans[0].pronunciation, "かみ");
    EXPECT_FALSE(spans[0].is_trivial);
    EXPECT_EQ(spans[1].text, "さ");
    EXPECT_EQ(spans[1].pronunciation, "さ");
    EXPECT_TRUE(spans[1].is_trivial);
    EXPECT_EQ(spans[2].text, "ま");
    EXPECT_EQ(spans[2].pronunciation, "ま");
    EXPECT_TRUE(spans[2].is_trivial);
  }

  // Mixed non-trivial + trivial sub-spans inside a single indivisible
  // `icu::Edits` replacement must merge with `is_trivial = lhs && rhs = false`
  // regardless of order so furigana is never dropped on compound symbols.
  {
    constexpr absl::string_view kRawSym = "㍿";
    icu::Edits edits;
    edits.addReplace(3, 6);  // 3-byte symbol -> 6-byte normalized string.

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> kanji_then_kana,
        engine.AlignTokenPronunciation(
            kRawSym, edits, /*orig_byte_begin=*/0, kRawSym.size(), "株さ",
            /*norm_byte_begin=*/0, "かぶさ",
            WebDemoPronCompareOptions{.mode =
                                          WebDemoPronCompareMode::kStrict}));
    ASSERT_EQ(kanji_then_kana.size(), 1u);
    EXPECT_EQ(kanji_then_kana[0].text, "㍿");
    EXPECT_EQ(kanji_then_kana[0].pronunciation, "かぶさ");
    EXPECT_FALSE(kanji_then_kana[0].is_trivial);

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> kana_then_kanji,
        engine.AlignTokenPronunciation(
            kRawSym, edits, /*orig_byte_begin=*/0, kRawSym.size(), "さ株",
            /*norm_byte_begin=*/0, "さかぶ",
            WebDemoPronCompareOptions{.mode =
                                          WebDemoPronCompareMode::kStrict}));
    ASSERT_EQ(kana_then_kanji.size(), 1u);
    EXPECT_EQ(kana_then_kanji[0].text, "㍿");
    EXPECT_EQ(kana_then_kanji[0].pronunciation, "さかぶ");
    EXPECT_FALSE(kana_then_kanji[0].is_trivial);
  }
}

TEST(MecariWebDemoEngineTest, FineGrainedVsCoarseAndForeignScriptAlignment) {
  MecariWebDemoEngine engine;
  ABSL_ASSERT_OK(
      engine.LoadPronAlignerBytes(MakeTestPronAlignerFlatBufferBytes()));

  // Fine-grained ON (default): splits multi-kanji words per kanji while keeping
  // jukujikun grouped and contiguous foreign-script letters merged.
  {
    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> tokyo_fine,
        engine.AlignPronunciation("東京", "とうきょう",
                                  WebDemoPronCompareOptions{
                                      .mode = WebDemoPronCompareMode::kStrict,
                                      .fine_grained = true,
                                  }));
    ASSERT_EQ(tokyo_fine.size(), 2u);
    EXPECT_EQ(tokyo_fine[0].text, "東");
    EXPECT_EQ(tokyo_fine[0].pronunciation, "とう");
    EXPECT_FALSE(tokyo_fine[0].is_trivial);
    EXPECT_FALSE(tokyo_fine[0].is_foreign_script);
    EXPECT_EQ(tokyo_fine[1].text, "京");
    EXPECT_EQ(tokyo_fine[1].pronunciation, "きょう");
    EXPECT_FALSE(tokyo_fine[1].is_trivial);
    EXPECT_FALSE(tokyo_fine[1].is_foreign_script);

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> kyo_jukujikun,
        engine.AlignPronunciation("今日", "きょう",
                                  WebDemoPronCompareOptions{
                                      .mode = WebDemoPronCompareMode::kStrict,
                                      .fine_grained = true,
                                  }));
    ASSERT_EQ(kyo_jukujikun.size(), 1u);
    EXPECT_EQ(kyo_jukujikun[0].text, "今日");
    EXPECT_EQ(kyo_jukujikun[0].pronunciation, "きょう");
    EXPECT_FALSE(kyo_jukujikun[0].is_trivial);
    EXPECT_FALSE(kyo_jukujikun[0].is_foreign_script);

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> oled_fine,
        engine.AlignPronunciation("有機EL", "ゆうきいーえる",
                                  WebDemoPronCompareOptions{
                                      .mode = WebDemoPronCompareMode::kStrict,
                                      .fine_grained = true,
                                  }));
    ASSERT_EQ(oled_fine.size(), 3u);
    EXPECT_EQ(oled_fine[0].text, "有");
    EXPECT_EQ(oled_fine[0].pronunciation, "ゆう");
    EXPECT_FALSE(oled_fine[0].is_foreign_script);
    EXPECT_EQ(oled_fine[1].text, "機");
    EXPECT_EQ(oled_fine[1].pronunciation, "き");
    EXPECT_FALSE(oled_fine[1].is_foreign_script);
    EXPECT_EQ(oled_fine[2].text, "EL");
    EXPECT_EQ(oled_fine[2].pronunciation, "いーえる");
    EXPECT_TRUE(oled_fine[2].is_foreign_script);
  }

  // Fine-grained OFF: merges contiguous non-trivial kanji spans while keeping
  // kanji vs foreign-script boundaries split (`"有機"` + `"EL"`).
  {
    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> tokyo_coarse,
        engine.AlignPronunciation("東京", "とうきょう",
                                  WebDemoPronCompareOptions{
                                      .mode = WebDemoPronCompareMode::kStrict,
                                      .fine_grained = false,
                                  }));
    ASSERT_EQ(tokyo_coarse.size(), 1u);
    EXPECT_EQ(tokyo_coarse[0].text, "東京");
    EXPECT_EQ(tokyo_coarse[0].pronunciation, "とうきょう");
    EXPECT_FALSE(tokyo_coarse[0].is_foreign_script);

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> oled_coarse,
        engine.AlignPronunciation("有機EL", "ゆうきいーえる",
                                  WebDemoPronCompareOptions{
                                      .mode = WebDemoPronCompareMode::kStrict,
                                      .fine_grained = false,
                                  }));
    ASSERT_EQ(oled_coarse.size(), 2u);
    EXPECT_EQ(oled_coarse[0].text, "有機");
    EXPECT_EQ(oled_coarse[0].pronunciation, "ゆうき");
    EXPECT_FALSE(oled_coarse[0].is_foreign_script);
    EXPECT_EQ(oled_coarse[1].text, "EL");
    EXPECT_EQ(oled_coarse[1].pronunciation, "いーえる");
    EXPECT_TRUE(oled_coarse[1].is_foreign_script);
  }

  // `merge_trivial_spans = true` (`Trivial kana: Show all` + Fine-grained ON)
  // merges trivial kana runs while preserving foreign-script separation.
  {
    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> gpan_all_fine,
        engine.AlignPronunciation("Gパン", "じーぱん",
                                  WebDemoPronCompareOptions{
                                      .mode = WebDemoPronCompareMode::kStrict,
                                      .fine_grained = true,
                                      .merge_trivial_spans = true,
                                  }));
    ASSERT_EQ(gpan_all_fine.size(), 2u);
    EXPECT_EQ(gpan_all_fine[0].text, "G");
    EXPECT_EQ(gpan_all_fine[0].pronunciation, "じー");
    EXPECT_FALSE(gpan_all_fine[0].is_trivial);
    EXPECT_TRUE(gpan_all_fine[0].is_foreign_script);
    EXPECT_EQ(gpan_all_fine[1].text, "パン");
    EXPECT_EQ(gpan_all_fine[1].pronunciation, "ぱん");
    EXPECT_TRUE(gpan_all_fine[1].is_trivial);
    EXPECT_FALSE(gpan_all_fine[1].is_foreign_script);
  }

  // `is_foreign_script` is evaluated on normalized text before `icu::Edits`
  // projection (`"Ⓐ案"` -> `"A案"`, where raw `"Ⓐ"` is USCRIPT_COMMON).
  {
    constexpr absl::string_view kRawCircledA = "Ⓐ案";
    icu::Edits edits;
    ABSL_ASSERT_OK_AND_ASSIGN(const std::string normalized,
                              NormalizeAndRewrite(kRawCircledA, &edits));
    ASSERT_EQ(normalized, "A案");

    ABSL_ASSERT_OK_AND_ASSIGN(
        const std::vector<WebDemoAlignedSpan> spans,
        engine.AlignTokenPronunciation(
            kRawCircledA, edits, /*orig_byte_begin=*/0, kRawCircledA.size(),
            normalized, /*norm_byte_begin=*/0, "えーあん",
            WebDemoPronCompareOptions{
                .mode = WebDemoPronCompareMode::kStrict,
                .fine_grained = true,
            }));
    ASSERT_EQ(spans.size(), 2u);
    EXPECT_EQ(spans[0].text, "Ⓐ");
    EXPECT_EQ(spans[0].pronunciation, "えー");
    EXPECT_TRUE(spans[0].is_foreign_script);
    EXPECT_EQ(spans[1].text, "案");
    EXPECT_EQ(spans[1].pronunciation, "あん");
    EXPECT_FALSE(spans[1].is_foreign_script);
  }
}

WebDemoPronPart AccentedPart(absl::string_view pron, bool phrase_start,
                             bool low_onset, uint8_t type) {
  WebDemoPronPart part;
  part.pronunciation = std::string(pron);
  part.has_accent = true;
  part.phrase_start = phrase_start;
  part.low_onset = low_onset;
  part.accent_type = type;
  return part;
}

// Keihan-type fields (A6): 箸を使う。 = 箸(^Lはし)を(お)使う(^つかう)。{sil-m}
TEST(MecariWebDemoKeihanTest, PopulateKeihanPitch) {
  std::vector<WebDemoToken> tokens(4);
  tokens[0].pron_parts = {AccentedPart("はし", true, true, 0)};
  tokens[1].pron_parts = {AccentedPart("お", false, false, 0)};
  tokens[2].pron_parts = {AccentedPart("つかう", true, false, 0)};
  WebDemoPronPart pause;
  pause.pronunciation = "sil-m";
  tokens[3].pron_parts = {pause};
  ABSL_ASSERT_OK(PopulateKeihanPitch(tokens));
  EXPECT_EQ(tokens[0].pron_parts[0].pitch, "LL");
  EXPECT_TRUE(tokens[0].pron_parts[0].low_onset);
  EXPECT_EQ(tokens[1].pron_parts[0].pitch, "H");
  EXPECT_TRUE(tokens[1].pron_parts[0].low_onset);  // the phrase register
  EXPECT_EQ(tokens[2].pron_parts[0].pitch, "HHH");
  EXPECT_FALSE(tokens[2].pron_parts[0].low_onset);
  EXPECT_EQ(tokens[3].pron_parts[0].pitch, "");
  EXPECT_FALSE(tokens[3].pron_parts[0].low_onset);
}

// Moras are counted as in `CountMoras` (small kana join the previous mora).
TEST(MecariWebDemoKeihanTest, PopulateKeihanPitchCountsMoras) {
  std::vector<WebDemoToken> tokens(2);
  tokens[0].pron_parts = {AccentedPart("きょー", true, false, 1)};
  tokens[1].pron_parts = {AccentedPart("わ", false, false, 0)};
  ABSL_ASSERT_OK(PopulateKeihanPitch(tokens));
  EXPECT_EQ(tokens[0].pron_parts[0].pitch, "HL");
  EXPECT_EQ(tokens[1].pron_parts[0].pitch, "L");
}

TEST(MecariWebDemoKeihanTest, PopulateKeihanPitchRejectsLowOnsetNucleus1) {
  std::vector<WebDemoToken> tokens(1);
  tokens[0].pron_parts = {AccentedPart("あめ", true, true, 1)};
  EXPECT_THAT(PopulateKeihanPitch(tokens),
              StatusIs(absl::StatusCode::kInvalidArgument));
}

// Two-stage analysis (A7) with the tiny models of mecari/keihan/testdata.
std::string ReadKeihanTestModel(absl::string_view name) {
  std::string bytes;
  CHECK_OK(filesystem::GetContents(
      ::mecari::testing::GetDataDependencyFilepath(
          absl::StrCat("mecari/mecari/keihan/testdata/", name)),
      &bytes, /*is_binary=*/true));
  return bytes;
}

class MecariWebDemoTwoStageTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ABSL_ASSERT_OK(
        engine_.LoadModelBytes("tokyo", ReadKeihanTestModel("tokyo.model")));
    ABSL_ASSERT_OK(
        engine_.LoadModelBytes("keihan", ReadKeihanTestModel("keihan.model")));
  }

  MecariWebDemoEngine engine_;
};

// Stage 1's tokens (with their offsets) and pronunciations, stage 2's accents
// and the Keihan-type fields.
TEST_F(MecariWebDemoTwoStageTest, KeihanAccentsOnStage1Tokens) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const WebDemoAnalysisResult result,
      engine_.AnalyzeTwoStage("tokyo", "keihan", "雨が降る。"));
  EXPECT_TRUE(result.has_pitch_accent);
  EXPECT_TRUE(result.has_keihan_fields);
  EXPECT_FALSE(result.two_stage_fell_back);
  ASSERT_EQ(result.tokens.size(), 4);
  EXPECT_EQ(result.tokens[0].surface, "雨");
  EXPECT_EQ(result.tokens[0].orig_byte_end, 3);
  const WebDemoPronPart& ame = result.tokens[0].pron_parts[0];
  EXPECT_EQ(ame.pronunciation, "あめ");
  EXPECT_TRUE(ame.phrase_start);
  EXPECT_TRUE(ame.low_onset);  // 雨(^Lあめ!)
  EXPECT_EQ(ame.accent_type, 2);
  EXPECT_EQ(ame.pitch, "LH");
  EXPECT_EQ(result.tokens[1].pron_parts[0].pitch, "L");
}

// Stage 2 reads 侍郎 as じろう: stage 1's じろー with the rule-converted
// accent (3 moras, heiban -> L0).
TEST_F(MecariWebDemoTwoStageTest, FallsBackToRuleConversion) {
  ABSL_ASSERT_OK_AND_ASSIGN(
      const WebDemoAnalysisResult result,
      engine_.AnalyzeTwoStage("tokyo", "keihan", "侍郎だ。"));
  EXPECT_TRUE(result.has_keihan_fields);
  EXPECT_TRUE(result.two_stage_fell_back);
  ASSERT_EQ(result.tokens.size(), 3);
  const WebDemoPronPart& jiro = result.tokens[0].pron_parts[0];
  EXPECT_EQ(jiro.pronunciation, "じろー");
  EXPECT_TRUE(jiro.low_onset);
  EXPECT_EQ(jiro.accent_type, 0);
  EXPECT_EQ(jiro.pitch, "LLL");
  EXPECT_EQ(result.tokens[1].pron_parts[0].pitch, "H");
}

TEST_F(MecariWebDemoTwoStageTest, RejectsWrongModels) {
  EXPECT_THAT(engine_.AnalyzeTwoStage("keihan", "keihan", "雨が降る。"),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(engine_.AnalyzeTwoStage("tokyo", "missing", "雨が降る。"),
              StatusIs(absl::StatusCode::kNotFound));
}

// The two-stage result keeps stage 1's lattices (stage 1 is analyzed once).
TEST_F(MecariWebDemoTwoStageTest, TwoStageKeepsStage1Lattices) {
  ABSL_ASSERT_OK_AND_ASSIGN(const WebDemoAnalysisResult tokyo,
                            engine_.Analyze("tokyo", "雨が降る。"));
  ABSL_ASSERT_OK_AND_ASSIGN(
      const WebDemoAnalysisResult result,
      engine_.AnalyzeTwoStage("tokyo", "keihan", "雨が降る。"));
  EXPECT_EQ(result.lattice_json, tokyo.lattice_json);
  EXPECT_EQ(result.accent_lattice_json, tokyo.accent_lattice_json);
}

// Converter mode (E3, `mecari_analyze_main --keihan`): stage 1's tokens and
// pronunciations with the accents converted by the learned converter. The
// expected accents are those of `mecari_analyze_main --keihan` with the same
// model: 雨(^あ!め)が(が)降る(^Lふる!)。{sil-m}, from the Tokyo-type
// 雨(^あ!め)が(が)降る(^ふ!る)。{sil-m}.
TEST_F(MecariWebDemoTwoStageTest, KeihanConvertedKeepsStage1Tokens) {
  ABSL_ASSERT_OK_AND_ASSIGN(const WebDemoAnalysisResult tokyo,
                            engine_.Analyze("tokyo", "雨が降る。"));
  ABSL_ASSERT_OK_AND_ASSIGN(
      const WebDemoAnalysisResult result,
      engine_.AnalyzeKeihanConverted("tokyo", "雨が降る。"));
  EXPECT_FALSE(tokyo.has_keihan_fields);
  EXPECT_TRUE(result.has_pitch_accent);
  EXPECT_TRUE(result.has_keihan_fields);
  EXPECT_FALSE(result.two_stage_fell_back);
  EXPECT_EQ(result.normalized_text, tokyo.normalized_text);
  EXPECT_EQ(result.lattice_json, tokyo.lattice_json);
  EXPECT_EQ(result.accent_lattice_json, tokyo.accent_lattice_json);
  ASSERT_EQ(result.tokens.size(), tokyo.tokens.size());
  for (size_t i = 0; i < result.tokens.size(); ++i) {
    EXPECT_EQ(result.tokens[i].surface, tokyo.tokens[i].surface);
    EXPECT_EQ(result.tokens[i].orig_byte_begin,
              tokyo.tokens[i].orig_byte_begin);
    EXPECT_EQ(result.tokens[i].orig_byte_end, tokyo.tokens[i].orig_byte_end);
    ASSERT_EQ(result.tokens[i].pron_parts.size(),
              tokyo.tokens[i].pron_parts.size());
    for (size_t j = 0; j < result.tokens[i].pron_parts.size(); ++j) {
      EXPECT_EQ(result.tokens[i].pron_parts[j].pronunciation,
                tokyo.tokens[i].pron_parts[j].pronunciation);
    }
  }
  ASSERT_EQ(result.tokens.size(), 4);
  const WebDemoPronPart& ame = result.tokens[0].pron_parts[0];
  EXPECT_TRUE(ame.phrase_start);
  EXPECT_FALSE(ame.low_onset);
  EXPECT_EQ(ame.accent_type, 1);
  EXPECT_EQ(ame.pitch, "HL");
  EXPECT_EQ(result.tokens[1].pron_parts[0].pitch, "L");
  const WebDemoPronPart& furu = result.tokens[2].pron_parts[0];
  EXPECT_TRUE(furu.phrase_start);
  EXPECT_TRUE(furu.low_onset);
  EXPECT_EQ(furu.accent_type, 2);
  EXPECT_EQ(furu.pitch, "LH");
  // Tokyo-type 降る(^ふ!る) in the plain analysis.
  EXPECT_FALSE(tokyo.tokens[2].pron_parts[0].low_onset);
  EXPECT_EQ(tokyo.tokens[2].pron_parts[0].accent_type, 1);
  EXPECT_EQ(tokyo.tokens[2].pron_parts[0].pitch, "");
  EXPECT_EQ(result.tokens[3].pron_parts[0].pronunciation, "sil-m");
  EXPECT_EQ(result.tokens[3].pron_parts[0].pitch, "");
}

TEST_F(MecariWebDemoTwoStageTest, KeihanConvertedEmptyInput) {
  ABSL_ASSERT_OK_AND_ASSIGN(const WebDemoAnalysisResult result,
                            engine_.AnalyzeKeihanConverted("tokyo", "  "));
  EXPECT_TRUE(result.tokens.empty());
  EXPECT_EQ(result.trailing_whitespace, "  ");
}

TEST_F(MecariWebDemoTwoStageTest, KeihanConvertedRejectsWrongModels) {
  EXPECT_THAT(engine_.AnalyzeKeihanConverted("keihan", "雨が降る。"),
              StatusIs(absl::StatusCode::kInvalidArgument));
  EXPECT_THAT(engine_.AnalyzeKeihanConverted("missing", "雨が降る。"),
              StatusIs(absl::StatusCode::kNotFound));
}

}  // namespace
}  // namespace mecari::web_demo
