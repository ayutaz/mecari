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

import './mecari-ruby';
import {MecariRuby} from './mecari-ruby';
import {
  AlignedPronSpan,
  RubyAlignmentProvider,
  RubyRenderConfig,
  RubyToken,
  renderTokensToRubyDom,
} from './ruby_renderer';

const SMALL_YOOON = new Set([
  'ゃ',
  'ゅ',
  'ょ',
  'ぁ',
  'ぃ',
  'ぅ',
  'ぇ',
  'ぉ',
  'ャ',
  'ュ',
  'ョ',
  'ァ',
  'ィ',
  'ゥ',
  'ェ',
  'ォ',
]);

function simpleSplitMoras(pron: string): string[] {
  const cps = Array.from(pron);
  const moras: string[] = [];
  for (let i = 0; i < cps.length; i++) {
    if (i + 1 < cps.length && SMALL_YOOON.has(cps[i + 1])) {
      moras.push(cps[i] + cps[i + 1]);
      i++;
    } else {
      moras.push(cps[i]);
    }
  }
  return moras;
}

function simpleToKatakana(pron: string): string {
  return Array.from(pron)
    .map((ch) => {
      const cp = ch.codePointAt(0)!;
      return (cp >= 0x3041 && cp <= 0x3096) || cp === 0x309d || cp === 0x309e
        ? String.fromCodePoint(cp + 0x60)
        : ch;
    })
    .join('');
}

function createFakeProvider(
  alignments: Record<string, readonly AlignedPronSpan[]>,
  hasPronAligner = true,
): RubyAlignmentProvider {
  return {
    hasPronAligner,
    alignPronunciation(
      surface: string,
      pronunciation: string,
      _config: RubyRenderConfig,
      token?: RubyToken,
    ): readonly AlignedPronSpan[] {
      const keySurface = token?.normalizedSurface ?? surface;
      return (
        alignments[`${keySurface}|${pronunciation}`] ??
        alignments[`${surface}|${pronunciation}`] ??
        []
      );
    },
    splitIntoMorasForRuby(pron: string): readonly string[] {
      return simpleSplitMoras(pron);
    },
    countMoras(pron: string): number {
      return simpleSplitMoras(pron).length;
    },
    isSpecialPronunciation(pron: string): boolean {
      return pron === '∅' || pron === '*' || pron.startsWith('sil');
    },
    toKatakana(pron: string): string {
      return simpleToKatakana(pron);
    },
  };
}

const DEFAULT_CONFIG: RubyRenderConfig = {
  pronCompareMode: 'strict',
  vowelEqChoonpu: false,
  haEqWa: false,
  heEqE: false,
  woEqO: false,
  pauseRenderMode: 'none',
  annotateSemiotics: true,
  displayPitchAccents: false,
};

describe('<mecari-ruby> and renderTokensToRubyDom', () => {
  it('registers <mecari-ruby> custom element and renders into Light DOM', () => {
    expect(customElements.get('mecari-ruby')).toBe(MecariRuby);
    const el = document.createElement('mecari-ruby') as MecariRuby;
    expect(el instanceof MecariRuby).toBeTrue();
    expect(el.shadowRoot).toBeNull();

    const tokens: RubyToken[] = [
      {
        leadingWhitespace: ' ',
        surface: '３月',
        normalizedSurface: '3月',
        isSemiotic: true,
        pronParts: [
          {
            pronunciation: 'さんがつ',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'は',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'は',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      '3月|さんがつ': [
        {text: '３月', pronunciation: 'さんがつ', isTrivial: false},
      ],
      'は|は': [{text: 'は', pronunciation: 'は', isTrivial: true}],
    });

    el.render(tokens, DEFAULT_CONFIG, provider, ' ');
    expect(el.textContent).toBe(' ３月(さんがつ)は ');

    el.clear();
    expect(el.childNodes.length).toBe(0);
  });

  it('emits <rp>(</rp><rt>...</rt><rp>)</rp> only on non-empty <rt> and omits <rp> on trivial kana', () => {
    const container = document.createElement('mecari-ruby') as MecariRuby;
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '晴れ',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'はれ',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'でした',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'でした',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      '晴れ|はれ': [
        {text: '晴', pronunciation: 'は', isTrivial: false},
        {text: 'れ', pronunciation: 'れ', isTrivial: true},
      ],
      'でした|でした': [
        {text: 'でした', pronunciation: 'でした', isTrivial: true},
      ],
    });

    container.render(tokens, DEFAULT_CONFIG, provider);

    const rubies = container.querySelectorAll(':scope > ruby.ruby-mecari');
    expect(rubies.length).toBe(2);

    const firstRps = rubies[0].querySelectorAll(':scope > rp');
    expect(firstRps.length).toBe(2);
    expect(firstRps[0].textContent).toBe('(');
    expect(firstRps[1].textContent).toBe(')');

    const firstRts = rubies[0].querySelectorAll(':scope > rt');
    expect(firstRts.length).toBe(2);
    expect(firstRts[0].textContent).toBe('は');
    expect(firstRts[1].textContent).toBe('');

    const secondRps = rubies[1].querySelectorAll(':scope > rp');
    expect(secondRps.length).toBe(0);
    const secondRts = rubies[1].querySelectorAll(':scope > rt');
    expect(secondRts.length).toBe(1);
    expect(secondRts[0].textContent).toBe('');

    expect(container.textContent).toBe('晴(は)れでした');
  });

  it('omits <rp> and stray spaces when sil-* pauses are hidden in single or multi-part tokens', () => {
    const container = document.createElement('mecari-ruby') as MecariRuby;
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '、',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'sil-p',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '日曜日、',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'にちようび',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
          {
            pronunciation: 'sil-p',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({});

    container.render(
      tokens,
      {...DEFAULT_CONFIG, pauseRenderMode: 'none'},
      provider,
    );

    const rubies = container.querySelectorAll(':scope > ruby.ruby-mecari');
    expect(rubies.length).toBe(2);
    // Pure pause token with pauseRenderMode='none' has empty <rt> and NO <rp>.
    expect(rubies[0].querySelectorAll(':scope > rp').length).toBe(0);
    expect(rubies[0].querySelector(':scope > rt')!.textContent).toBe('');

    // Multi-part token with trailing hidden sil-p has NO trailing space in <rt>.
    expect(rubies[1].querySelector(':scope > rt')!.textContent).toBe(
      'にちようび',
    );
    expect(container.textContent).toBe('、日曜日、(にちようび)');
  });

  it('omits ∅ empty pronunciations without <rp>, <rt> text, or clipboard artifacts in single and multi-part tokens', () => {
    const el = document.createElement('mecari-ruby') as MecariRuby;
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: 'ジャン',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'じゃん',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '＝',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: '∅',
            hasAccent: true,
            phraseStart: true,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '１ー２',
        normalizedSurface: '1-2',
        isSemiotic: true,
        pronParts: [
          {
            pronunciation: 'いち',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
          {
            pronunciation: '∅',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
          {
            pronunciation: 'に',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      'ジャン|じゃん': [
        {text: 'ジャン', pronunciation: 'じゃん', isTrivial: true},
      ],
    });

    el.render(tokens, {...DEFAULT_CONFIG, displayPitchAccents: true}, provider);

    const rubies = el.querySelectorAll(':scope > ruby.ruby-mecari');
    expect(rubies.length).toBe(3);

    // Pure `∅` token renders no <rp>, empty <rt>, and no `∅` even with pitch enabled.
    expect(rubies[1].querySelectorAll(':scope > rp').length).toBe(0);
    expect(rubies[1].querySelector(':scope > rt')!.textContent).toBe('');

    // Multi-part token containing `∅` omits `∅` cleanly without extra spaces.
    expect(rubies[2].querySelector(':scope > rt')!.textContent).toBe('いち に');

    expect(el.textContent).not.toContain('∅');
    expect(el.toPlainText()).toBe('ジャン(じゃ↓ん)＝１ー２(いち に)');
    expect(el.toClipboardHtml()).not.toContain('∅');
    expect(el.toClipboardHtml()).toContain(
      '＝<ruby>１ー２<rp>(</rp><rt>いち に</rt><rp>)</rp></ruby>',
    );
  });

  it('omits * unknown pronunciations without <rp>, <rt> text, or clipboard artifacts while preserving literal * surface text', () => {
    const el = document.createElement('mecari-ruby') as MecariRuby;
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '😀',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: '*',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '*',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: '*',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '１？２',
        normalizedSurface: '1?2',
        isSemiotic: true,
        pronParts: [
          {
            pronunciation: 'いち',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
          {
            pronunciation: '*',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
          {
            pronunciation: 'に',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({});

    for (const pronCompareMode of ['strict', 'all'] as const) {
      el.render(
        tokens,
        {...DEFAULT_CONFIG, pronCompareMode, displayPitchAccents: true},
        provider,
      );

      const rubies = el.querySelectorAll(':scope > ruby.ruby-mecari');
      expect(rubies.length).toBe(3);

      // Unknown emoji token: empty <rt>, no <rp>, no pitch markers.
      expect(rubies[0].querySelectorAll(':scope > rp').length).toBe(0);
      expect(rubies[0].querySelector(':scope > rt')!.textContent).toBe('');

      // Literal `*` surface with `*` unknown pron: base `*` preserved, <rt> empty.
      expect(rubies[1].querySelectorAll(':scope > rp').length).toBe(0);
      expect(rubies[1].querySelector(':scope > rt')!.textContent).toBe('');

      // Multi-part token with `*` in the middle: omits `*` without extra spaces.
      expect(rubies[2].querySelector(':scope > rt')!.textContent).toBe(
        'いち に',
      );

      expect(el.toPlainText()).toBe('😀*１？２(いち に)');
      expect(el.toClipboardHtml()).toBe(
        '<span lang="ja">😀*<ruby>１？２<rp>(</rp><rt>いち に</rt><rp>)</rp></ruby></span>',
      );
    }
  });

  it('renders pitch-accent markers without inner <rp> tags inside .ruby-mecari__pitch', () => {
    const container = document.createElement('div');
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '生',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'なま',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'ビール',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'びーる',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      '生|なま': [{text: '生', pronunciation: 'なま', isTrivial: false}],
      'ビール|びーる': [
        {text: 'ビ', pronunciation: 'び', isTrivial: true},
        {text: 'ー', pronunciation: 'ー', isTrivial: true},
        {text: 'ル', pronunciation: 'る', isTrivial: true},
      ],
    });

    renderTokensToRubyDom(
      tokens,
      {...DEFAULT_CONFIG, pronCompareMode: 'fuzzy', displayPitchAccents: true},
      provider,
      container,
    );

    const outerRubies = container.querySelectorAll(':scope > ruby.ruby-mecari');
    expect(outerRubies.length).toBe(2);

    // First token on line omits leading `/` while keeping down-pitch `↓`.
    const firstPitchRuby = outerRubies[0].querySelector(
      'rt ruby.ruby-mecari__pitch',
    );
    expect(firstPitchRuby).not.toBeNull();
    expect(
      firstPitchRuby!.querySelector('.ruby-mecari__pitch__phrase-start'),
    ).toBeNull();
    expect(
      firstPitchRuby!.querySelector('.ruby-mecari__pitch__down-pitch')
        ?.textContent,
    ).toBe('↓');

    // Subsequent phrase renders both `/` and `↓` without inner <rp> tags.
    const outerRts = outerRubies[1].querySelectorAll(':scope > rt');
    expect(outerRts.length).toBe(3);

    const pitchRuby = outerRts[0].querySelector('ruby.ruby-mecari__pitch');
    expect(pitchRuby).not.toBeNull();
    expect(pitchRuby!.querySelectorAll('rp').length).toBe(0);
    expect(
      pitchRuby!.querySelector('.ruby-mecari__pitch__phrase-start')
        ?.textContent,
    ).toBe('/');
    expect(
      pitchRuby!.querySelector('.ruby-mecari__pitch__down-pitch')?.textContent,
    ).toBe('↓');
    expect(outerRts[1].textContent).toBe('');
    expect(outerRts[2].textContent).toBe('');
  });

  it('handles multi-subnode semiotic compound tokens, toggles annotateSemiotics, and never colors semiotics green', () => {
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '３月１日',
        normalizedSurface: '3月1日',
        isSemiotic: true,
        pronParts: [
          {
            pronunciation: 'さんがつ',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
          },
          {
            pronunciation: 'ついたち',
            hasAccent: true,
            phraseStart: false,
            accentType: 4,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '祝日',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'しゅくじつ',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      '3月1日|さんがつついたち': [
        {text: '３月', pronunciation: 'さんがつ', isTrivial: false},
        {text: '１日', pronunciation: 'ついたち', isTrivial: false},
      ],
      '祝日|しゅくじつ': [
        {text: '祝日', pronunciation: 'しゅくじつ', isTrivial: false},
      ],
    });

    // annotateSemiotics: true (default) -> <rp>(<rt>...</rt>)</rp>, no green class.
    {
      const el = document.createElement('mecari-ruby') as MecariRuby;
      el.render(
        tokens,
        {
          ...DEFAULT_CONFIG,
          annotateSemiotics: true,
          displayPitchAccents: true,
        },
        provider,
      );
      const rubies = el.querySelectorAll(':scope > ruby.ruby-mecari');
      expect(rubies[0].classList.contains('ruby-mecari--semiotic')).toBeFalse();
      expect(rubies[0].hasAttribute('data-semiotic-mode')).toBeFalse();
      const outerRts = rubies[0].querySelectorAll(':scope > rt');
      expect(outerRts.length).toBe(2);
      expect(outerRts[0].textContent).toBe('さ↓んがつ');
      expect(outerRts[1].textContent).toBe('ついたち↓');
      expect(rubies[0].querySelectorAll(':scope > rp').length).toBe(4);
      expect(rubies[1].querySelector(':scope > rt')!.textContent).toBe(
        'しゅくじつ',
      );
    }

    // annotateSemiotics: false -> neither semiotic class nor <rt> content nor <rp>.
    {
      const el = document.createElement('mecari-ruby') as MecariRuby;
      el.render(
        tokens,
        {
          ...DEFAULT_CONFIG,
          annotateSemiotics: false,
          displayPitchAccents: true,
        },
        provider,
      );
      const rubies = el.querySelectorAll(':scope > ruby.ruby-mecari');
      expect(rubies[0].classList.contains('ruby-mecari--semiotic')).toBeFalse();
      expect(rubies[0].hasAttribute('data-semiotic-mode')).toBeFalse();
      const semioticRts = rubies[0].querySelectorAll(':scope > rt');
      expect(semioticRts.length).toBe(1);
      expect(semioticRts[0].textContent).toBe('');
      expect(rubies[0].querySelectorAll(':scope > rp').length).toBe(0);
      expect(rubies[1].querySelector(':scope > rt')!.textContent).toBe(
        'しゅくじつ',
      );
      expect(el.textContent).toBe('３月１日祝日(しゅくじつ)');
    }
  });

  it('renders Katakana ruby annotations on foreign-script words and foreign-script aligned spans while keeping Japanese and semiotic tokens in Hiragana', () => {
    const el = document.createElement('mecari-ruby') as MecariRuby;
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: 'Google',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'ぐーぐる',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
            isForeignScript: true,
          },
        ],
      },
      {
        leadingWhitespace: ' ',
        surface: 'Shake',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'しぇいく',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
            isForeignScript: true,
          },
        ],
      },
      {
        leadingWhitespace: ' ',
        surface: 'Tシャツ',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'てぃーしゃつ',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: ' ',
        surface: '10:30 AM',
        isSemiotic: true,
        pronParts: [
          {
            pronunciation: 'ごぜん',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
          {
            pronunciation: 'じゅうじ',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
          {
            pronunciation: 'さんじゅっぷん',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: ' ',
        surface: '東京',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'とうきょう',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      'Google|ぐーぐる': [
        {
          text: 'Google',
          pronunciation: 'ぐーぐる',
          isTrivial: false,
          isForeignScript: true,
        },
      ],
      'Shake|しぇいく': [
        {
          text: 'Shake',
          pronunciation: 'しぇいく',
          isTrivial: false,
          isForeignScript: true,
        },
      ],
      'Tシャツ|てぃーしゃつ': [
        {
          text: 'T',
          pronunciation: 'てぃー',
          isTrivial: false,
          isForeignScript: true,
        },
        {text: 'シャツ', pronunciation: 'しゃつ', isTrivial: true},
      ],
      '東京|とうきょう': [
        {text: '東京', pronunciation: 'とうきょう', isTrivial: false},
      ],
    });

    // Without pitch accents.
    el.render(tokens, DEFAULT_CONFIG, provider);
    expect(el.toPlainText()).toBe(
      'Google(グーグル) Shake(シェイク) T(ティー)シャツ 10:30 AM(ごぜん じゅうじ さんじゅっぷん) 東京(とうきょう)',
    );
    expect(el.toClipboardHtml()).toContain(
      '<ruby>Google<rp>(</rp><rt>グーグル</rt><rp>)</rp></ruby>',
    );
    expect(el.toClipboardHtml()).toContain(
      '<ruby>T<rp>(</rp><rt>ティー</rt><rp>)</rp></ruby>シャツ',
    );

    // With pitch accents (verifies Katakana digraph mora splitting on `シェ`).
    el.render(tokens, {...DEFAULT_CONFIG, displayPitchAccents: true}, provider);
    expect(el.toPlainText()).toBe(
      'Google(グ↓ーグル) Shake(/シェ↓イク) T(ティー)シャツ 10:30 AM(ごぜん じゅうじ さんじゅっぷん) 東京(とうきょう)',
    );
  });

  it('formats pauses when pauseRenderMode is symbol and escapes arbitrary HTML-like surface strings safely', () => {
    const container = document.createElement('div');
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: ' \n ',
        surface: '<img src=x onerror=alert(1)>',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'sil-s',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({});

    renderTokensToRubyDom(
      tokens,
      {...DEFAULT_CONFIG, pauseRenderMode: 'symbol'},
      provider,
      container,
    );

    expect(container.querySelector('img')).toBeNull();
    expect(container.querySelector('br')).not.toBeNull();
    const rt = container.querySelector('ruby.ruby-mecari > rt')!;
    expect(rt.textContent).toBe('⏸️');
  });

  it('serializes clean portable clipboard HTML and newline-preserving plain text via toClipboardHtml() and toPlainText()', () => {
    const el = document.createElement('mecari-ruby') as MecariRuby;
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '３月',
        normalizedSurface: '3月',
        isSemiotic: true,
        pronParts: [
          {
            pronunciation: 'さんがつ',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '１日',
        normalizedSurface: '1日',
        isSemiotic: true,
        pronParts: [
          {
            pronunciation: 'ついたち',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'は',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'は',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '\n\n',
        surface: '晴れ',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'はれ',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'でした',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'でした',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      '3月|さんがつ': [
        {text: '３月', pronunciation: 'さんがつ', isTrivial: false},
      ],
      '1日|ついたち': [
        {text: '１日', pronunciation: 'ついたち', isTrivial: false},
      ],
      'は|は': [{text: 'は', pronunciation: 'は', isTrivial: true}],
      '晴れ|はれ': [
        {text: '晴', pronunciation: 'は', isTrivial: false},
        {text: 'れ', pronunciation: 'れ', isTrivial: true},
      ],
      'でした|でした': [
        {text: 'でした', pronunciation: 'でした', isTrivial: true},
      ],
    });

    // 1. Default annotateSemiotics: true (no pitch accents, no green inline style).
    el.render(tokens, DEFAULT_CONFIG, provider, '\n');
    expect(el.toPlainText()).toBe(
      '３月(さんがつ)１日(ついたち)は\n\n晴(は)れでした\n',
    );
    expect(el.toClipboardHtml()).toBe(
      '<span lang="ja">' +
        '<ruby>３月<rp>(</rp><rt>さんがつ</rt><rp>)</rp></ruby>' +
        '<ruby>１日<rp>(</rp><rt>ついたち</rt><rp>)</rp></ruby>' +
        'は<br><br>' +
        '<ruby>晴<rp>(</rp><rt>は</rt><rp>)</rp></ruby>れでした<br>' +
        '</span>',
    );
    expect(el.toClipboardHtml()).not.toContain('ruby-mecari');
    expect(el.toClipboardHtml()).not.toContain('#0f766e');

    // 2. annotateSemiotics: false omits <rt> on semiotics without any inline color.
    el.render(tokens, {...DEFAULT_CONFIG, annotateSemiotics: false}, provider);
    expect(el.toPlainText()).toBe('３月１日は\n\n晴(は)れでした');
    expect(el.toClipboardHtml()).toBe(
      '<span lang="ja">' +
        '３月１日は<br><br>' +
        '<ruby>晴<rp>(</rp><rt>は</rt><rp>)</rp></ruby>れでした' +
        '</span>',
    );
    expect(el.toClipboardHtml()).not.toContain('#0f766e');

    // 3. Pitch accents serialize cleanly in both plain text and HTML, and HTML
    //    escaping neutralizes special characters.
    el.render(
      [
        tokens[0],
        {
          leadingWhitespace: '',
          surface: '１日',
          normalizedSurface: '1日',
          isSemiotic: true,
          pronParts: [
            {
              pronunciation: 'ついたち',
              hasAccent: true,
              phraseStart: true,
              accentType: 4,
            },
          ],
        },
        {
          leadingWhitespace: ' ',
          surface: '<a&"b">',
          isSemiotic: false,
          pronParts: [
            {
              pronunciation: 'えー',
              hasAccent: false,
              phraseStart: false,
              accentType: 0,
              isForeignScript: true,
            },
          ],
        },
      ],
      {...DEFAULT_CONFIG, displayPitchAccents: true},
      provider,
    );
    expect(el.toPlainText()).toBe(
      '３月(さ↓んがつ)１日(/ついたち↓) <a&"b">(エー)',
    );
    expect(el.toClipboardHtml()).toContain(
      'さ<span style="color:#c2410c;font-size:82%;font-weight:700">↓</span>んがつ',
    );
    expect(el.toClipboardHtml()).toContain(
      '<span style="color:#c2410c;font-size:82%;font-weight:700">/</span>ついたち<span style="color:#c2410c;font-size:82%;font-weight:700">↓</span>',
    );
    expect(el.toClipboardHtml()).not.toContain('vertical-align:text-top');
    expect(el.toClipboardHtml()).toContain('&lt;a&amp;&quot;b&quot;&gt;');
  });

  it('accumulates subnode slices into a single <rt> per aligned span when a multi-span token crosses subnode boundaries', () => {
    const el = document.createElement('mecari-ruby') as MecariRuby;
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '㍿テスト',
        normalizedSurface: '株式会社テスト',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'かぶしき',
            hasAccent: true,
            phraseStart: true,
            accentType: 0,
          },
          {
            pronunciation: 'がいしゃ',
            hasAccent: true,
            phraseStart: false,
            accentType: 1,
          },
          {
            pronunciation: 'てすと',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      '株式会社テスト|かぶしきがいしゃてすと': [
        {text: '㍿', pronunciation: 'かぶしきがいしゃ', isTrivial: false},
        {text: 'テスト', pronunciation: 'てすと', isTrivial: true},
      ],
    });

    el.render(tokens, DEFAULT_CONFIG, provider);
    // Exactly 2 <rt> elements (one for '㍿', one empty for trivial 'テスト'),
    // never an orphaned <rt> over an empty base string.
    const rtsWithoutPitch = el.querySelectorAll('ruby.ruby-mecari > rt');
    expect(rtsWithoutPitch.length).toBe(2);
    expect(rtsWithoutPitch[0].textContent).toBe('かぶしき がいしゃ');
    expect(rtsWithoutPitch[1].textContent).toBe('');
    expect(el.toPlainText()).toBe('㍿(かぶしき がいしゃ)テスト');
    expect(el.toClipboardHtml()).toBe(
      '<span lang="ja"><ruby>㍿<rp>(</rp><rt>かぶしき がいしゃ</rt><rp>)</rp></ruby>テスト</span>',
    );

    el.render(tokens, {...DEFAULT_CONFIG, displayPitchAccents: true}, provider);
    const rtsWithPitch = el.querySelectorAll('ruby.ruby-mecari > rt');
    expect(rtsWithPitch.length).toBe(2);
    expect(el.toPlainText()).toBe('㍿(かぶしき が↓いしゃ)テスト(/て↓すと)');
  });

  it('omits leading / at input start and after line breaks while preserving mid-line phrase boundaries', () => {
    const el = document.createElement('mecari-ruby') as MecariRuby;
    const provider = createFakeProvider({
      'これ|これ': [{text: 'これ', pronunciation: 'これ', isTrivial: true}],
      'は|は': [{text: 'は', pronunciation: 'は', isTrivial: true}],
      'テスト|てすと': [
        {text: 'テスト', pronunciation: 'てすと', isTrivial: true},
      ],
      '東京|とうきょう': [
        {text: '東京', pronunciation: 'とうきょう', isTrivial: false},
      ],
      '晴れ|はれ': [
        {text: '晴', pronunciation: 'は', isTrivial: false},
        {text: 'れ', pronunciation: 'れ', isTrivial: true},
      ],
    });

    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '「',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: '∅',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'これ',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'これ',
            hasAccent: true,
            phraseStart: true,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'は',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'は',
            hasAccent: true,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'テスト',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'てすと',
            hasAccent: true,
            phraseStart: true,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '\n',
        surface: '東京',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'とうきょう',
            hasAccent: true,
            phraseStart: true,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '晴れ',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'はれ',
            hasAccent: true,
            phraseStart: true,
            accentType: 2,
          },
        ],
      },
    ];

    el.render(tokens, {...DEFAULT_CONFIG, displayPitchAccents: true}, provider);
    // Line 1: leading `∅` does not consume line start, so initial flat trivial
    // `これ` omits redundant furigana, while mid-line flat `テスト` shows `/`.
    // Line 2: newline resets line start, so `東京` omits `/` and `晴れ` shows `/`.
    expect(el.toPlainText()).toBe(
      '「これはテスト(/てすと)\n東京(とうきょう)晴(/は)れ(れ↓)',
    );

    // Multi-part token at start of input suppresses `/` only on its first
    // spoken part and keeps `/` on the second part.
    const multiPartTokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '３月１日',
        normalizedSurface: '3月1日',
        isSemiotic: true,
        pronParts: [
          {
            pronunciation: 'さんがつ',
            hasAccent: true,
            phraseStart: true,
            accentType: 1,
          },
          {
            pronunciation: 'ついたち',
            hasAccent: true,
            phraseStart: true,
            accentType: 4,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '晴れ',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'はれ',
            hasAccent: true,
            phraseStart: true,
            accentType: 2,
          },
        ],
      },
    ];
    el.render(
      multiPartTokens,
      {...DEFAULT_CONFIG, displayPitchAccents: true},
      provider,
    );
    expect(el.toPlainText()).toBe(
      '３月１日(さ↓んがつ /ついたち↓)晴(/は)れ(れ↓)',
    );

    // Even when an initial semiotic is unannotated, subsequent phrases on the
    // same line still show `/`.
    el.render(
      multiPartTokens,
      {...DEFAULT_CONFIG, annotateSemiotics: false, displayPitchAccents: true},
      provider,
    );
    expect(el.toPlainText()).toBe('３月１日晴(/は)れ(れ↓)');
  });

  it('preserves leading and trailing spaces around line breaks in multi-line input', () => {
    const el = document.createElement('mecari-ruby') as MecariRuby;
    const tokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '東京',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'とうきょう',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: ' \n  ',
        surface: '大阪',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'おおさか',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];
    const provider = createFakeProvider({
      '東京|とうきょう': [
        {text: '東京', pronunciation: 'とうきょう', isTrivial: false},
      ],
      '大阪|おおさか': [
        {text: '大阪', pronunciation: 'おおさか', isTrivial: false},
      ],
    });

    el.render(tokens, DEFAULT_CONFIG, provider, '  \n ');
    expect(el.toPlainText()).toBe('東京(とうきょう) \n  大阪(おおさか)  \n ');
    expect(el.toClipboardHtml()).toBe(
      '<span lang="ja">' +
        '<ruby>東京<rp>(</rp><rt>とうきょう</rt><rp>)</rp></ruby> <br>  ' +
        '<ruby>大阪<rp>(</rp><rt>おおさか</rt><rp>)</rp></ruby>  <br> ' +
        '</span>',
    );
  });

  it('supports fineGrained per-kanji alignment, Show all + fineGrained, and normalized/per-subnode isForeignScript', () => {
    const el = document.createElement('mecari-ruby') as MecariRuby;
    const provider: RubyAlignmentProvider = {
      ...createFakeProvider({}),
      alignPronunciation(
        surface: string,
        pronunciation: string,
        config: RubyRenderConfig,
        token?: RubyToken,
      ): readonly AlignedPronSpan[] {
        const key = `${token?.normalizedSurface ?? surface}|${pronunciation}`;
        const fine = config.fineGrained ?? true;
        const mergeTrivial = config.pronCompareMode === 'all';
        if (key === '東京|とうきょう') {
          return fine
            ? [
                {text: '東', pronunciation: 'とう', isTrivial: false},
                {text: '京', pronunciation: 'きょう', isTrivial: false},
              ]
            : [{text: '東京', pronunciation: 'とうきょう', isTrivial: false}];
        }
        if (key === '今日|きょう') {
          return [{text: '今日', pronunciation: 'きょう', isTrivial: false}];
        }
        if (key === 'へ|へ') {
          return [{text: 'へ', pronunciation: 'へ', isTrivial: true}];
        }
        if (key === '行く|いく') {
          return [
            {text: '行', pronunciation: 'い', isTrivial: false},
            {text: 'く', pronunciation: 'く', isTrivial: true},
          ];
        }
        if (key === 'Gパン|じーぱん') {
          if (mergeTrivial) {
            return [
              {
                text: 'G',
                pronunciation: 'じー',
                isTrivial: false,
                isForeignScript: true,
              },
              {
                text: 'パン',
                pronunciation: 'ぱん',
                isTrivial: true,
                isForeignScript: false,
              },
            ];
          }
          return [
            {
              text: 'G',
              pronunciation: 'じー',
              isTrivial: false,
              isForeignScript: true,
            },
            {text: 'パ', pronunciation: 'ぱ', isTrivial: true},
            {text: 'ン', pronunciation: 'ん', isTrivial: true},
          ];
        }
        if (key === '有機EL|ゆうきいーえる') {
          return fine
            ? [
                {
                  text: '有',
                  pronunciation: 'ゆう',
                  isTrivial: false,
                  isForeignScript: false,
                },
                {
                  text: '機',
                  pronunciation: 'き',
                  isTrivial: false,
                  isForeignScript: false,
                },
                {
                  text: 'EL',
                  pronunciation: 'いーえる',
                  isTrivial: false,
                  isForeignScript: true,
                },
              ]
            : [
                {
                  text: '有機',
                  pronunciation: 'ゆうき',
                  isTrivial: false,
                  isForeignScript: false,
                },
                {
                  text: 'EL',
                  pronunciation: 'いーえる',
                  isTrivial: false,
                  isForeignScript: true,
                },
              ];
        }
        if (key === 'A|えー') {
          return [
            {
              text: 'Ⓐ',
              pronunciation: 'えー',
              isTrivial: false,
              isForeignScript: true,
            },
          ];
        }
        if (key === 'km|きろめーとる') {
          return [
            {
              text: '㎞',
              pronunciation: 'きろめーとる',
              isTrivial: false,
              isForeignScript: true,
            },
          ];
        }
        return [];
      },
    };

    const sentenceTokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '今日',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'きょう',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '東京',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'とうきょう',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: 'へ',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'へ',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
      {
        leadingWhitespace: '',
        surface: '行く',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'いく',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
          },
        ],
      },
    ];

    // Strict + Fine-grained ON (default): jukujikun grouped, multi-kanji split.
    el.render(sentenceTokens, {...DEFAULT_CONFIG, fineGrained: true}, provider);
    expect(el.toPlainText()).toBe('今日(きょう)東(とう)京(きょう)へ行(い)く');

    // Strict + Fine-grained OFF: multi-kanji grouped.
    el.render(
      sentenceTokens,
      {...DEFAULT_CONFIG, fineGrained: false},
      provider,
    );
    expect(el.toPlainText()).toBe('今日(きょう)東京(とうきょう)へ行(い)く');

    // Show all + Fine-grained ON vs OFF.
    el.render(
      sentenceTokens,
      {...DEFAULT_CONFIG, pronCompareMode: 'all', fineGrained: true},
      provider,
    );
    expect(el.toPlainText()).toBe(
      '今日(きょう)東(とう)京(きょう)へ(へ)行(い)く(く)',
    );
    el.render(
      sentenceTokens,
      {...DEFAULT_CONFIG, pronCompareMode: 'all', fineGrained: false},
      provider,
    );
    expect(el.toPlainText()).toBe(
      '今日(きょう)東京(とうきょう)へ(へ)行く(いく)',
    );

    // Gパン in Show all: Fine-grained ON keeps Katakana on G and Hiragana on パン.
    const gpanTokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: 'Gパン',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'じーぱん',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
            isForeignScript: false,
          },
        ],
      },
    ];
    el.render(
      gpanTokens,
      {...DEFAULT_CONFIG, pronCompareMode: 'all', fineGrained: true},
      provider,
    );
    expect(el.toPlainText()).toBe('G(ジー)パン(ぱん)');
    el.render(
      gpanTokens,
      {...DEFAULT_CONFIG, pronCompareMode: 'all', fineGrained: false},
      provider,
    );
    expect(el.toPlainText()).toBe('Gパン(じーぱん)');

    // 有機EL + Ⓐ + ㎞ + Tenji ㎡ (mixed foreign + Japanese subnodes).
    const symbolAndCompoundTokens: RubyToken[] = [
      {
        leadingWhitespace: '',
        surface: '有機EL',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'ゆうきいーえる',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
            isForeignScript: false,
          },
        ],
      },
      {
        leadingWhitespace: ' ',
        surface: 'Ⓐ',
        normalizedSurface: 'A',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'えー',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
            isForeignScript: true,
          },
        ],
      },
      {
        leadingWhitespace: ' ',
        surface: '㎞',
        normalizedSurface: 'km',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'きろめーとる',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
            isForeignScript: true,
          },
        ],
      },
      {
        leadingWhitespace: ' ',
        surface: '㎡',
        normalizedSurface: 'm²',
        isSemiotic: false,
        pronParts: [
          {
            pronunciation: 'えむ',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
            isForeignScript: true,
          },
          {
            pronunciation: 'の に じょー',
            hasAccent: false,
            phraseStart: false,
            accentType: 0,
            isForeignScript: false,
          },
        ],
      },
    ];

    el.render(
      symbolAndCompoundTokens,
      {...DEFAULT_CONFIG, fineGrained: true},
      provider,
    );
    expect(el.toPlainText()).toBe(
      '有(ゆう)機(き)EL(イーエル) Ⓐ(エー) ㎞(キロメートル) ㎡(エム の に じょー)',
    );

    el.render(
      symbolAndCompoundTokens,
      {...DEFAULT_CONFIG, fineGrained: false},
      provider,
    );
    expect(el.toPlainText()).toBe(
      '有機(ゆうき)EL(イーエル) Ⓐ(エー) ㎞(キロメートル) ㎡(エム の に じょー)',
    );
  });
});
