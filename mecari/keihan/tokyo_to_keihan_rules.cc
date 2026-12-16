// Copyright 2026 The Mecari Keihan fork contributors.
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

// 自動生成: keihan_tools.rules.write_cpp_table（手で編集しない）。
// 東京式の型 -> 京阪式ラベル（上野式）の多数決規則。Wiktionary の train 側の読みだけから作成。
//
// ライセンスの区分:
// - このファイルのコード（ConvertTokyoToKeihan）は上の Apache License 2.0。
// - 埋め込みの表（kTable）は、ja.wiktionary の編集者（ja.wiktionary contributors）の著作物から派生したデータ
//   （data/keihan/rules/tokyo_to_keihan.tsv と同じ規則）で、CC BY-SA 4.0
//   （https://creativecommons.org/licenses/by-sa/4.0/）で提供する。帰属と改変は data/keihan/LICENSE-DATA.md。
// - このファイルを含むバイナリ（mecari_analyze_main、ウェブデモの WASM など）は、上の表を CC BY-SA 4.0 の
//   条件で頒布することになる（リポジトリ直下の NOTICE を参照）。
//
// このファイルは次のヘッダー（A7 が tokyo_to_keihan_rules.h として用意する）を前提にする。
// 名前空間は付けない（必要なら A7 側で包む）。
//
//   struct KeihanLabel {
//     bool low_onset;  // true: 低起 (L)、false: 高起 (H)
//     int type;        // 核の位置（拍）。0 は核なし（H0/L0）。L1 は存在しない
//   };
//   // tokyo_type: 0=heiban(平板), 1=atamadaka(頭高), 2=nakadaka(中高), 3=odaka(尾高)
//   // 範囲外の mora_count (<1) / tokyo_type は H0 を返す。
//   // 1 拍語は東京の核 1 を頭高(1)として渡すこと（尾高にしない）。
//   // 核の位置は mora_count を超えないよう丸める。
//   KeihanLabel ConvertTokyoToKeihan(int mora_count, int tokyo_type);
//
// 規則のないキーは、拍数区分の「型を問わない」多数派、それも無ければ H0 で埋めてある。
#include "tokyo_to_keihan_rules.h"

namespace {

// kTable[拍数区分: 1,2,3,4+][東京の型: heiban,atamadaka,nakadaka,odaka]
const KeihanLabel kTable[4][4] = {
    {{false, 0}, {false, 0}, {false, 0}, {false, 0}},  // 1 拍
    {{false, 0}, {false, 1}, {false, 1}, {false, 1}},  // 2 拍
    {{true, 0}, {false, 1}, {false, 0}, {true, 2}},  // 3 拍
    {{false, 0}, {false, 1}, {false, 0}, {false, 0}},  // 4+ 拍
};

}  // namespace

KeihanLabel ConvertTokyoToKeihan(int mora_count, int tokyo_type) {
  if (mora_count < 1 || tokyo_type < 0 || tokyo_type > 3) return {false, 0};
  const int bucket = mora_count >= 4 ? 3 : mora_count - 1;
  KeihanLabel label = kTable[bucket][tokyo_type];
  if (label.type > mora_count) label.type = mora_count;
  return label;
}
