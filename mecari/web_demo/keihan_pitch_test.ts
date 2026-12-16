// Copyright 2026 The Mecari Keihan fork contributors.
// SPDX-License-Identifier: Apache-2.0

import {KeihanPitchToken, renderKeihanPitch} from './keihan_pitch';

const SMALL_KANA = new Set(['ゃ', 'ゅ', 'ょ', 'ぁ', 'ぃ', 'ぅ', 'ぇ', 'ぉ']);

function splitMoras(pron: string): string[] {
  const cps = Array.from(pron);
  const moras: string[] = [];
  for (let i = 0; i < cps.length; i++) {
    if (i + 1 < cps.length && SMALL_KANA.has(cps[i + 1])) {
      moras.push(cps[i] + cps[i + 1]);
      i++;
    } else {
      moras.push(cps[i]);
    }
  }
  return moras;
}

function part(
  pronunciation: string,
  pitch: string,
  phraseStart = false,
  lowOnset = false,
) {
  return {
    pronunciation,
    hasAccent: pitch.length > 0,
    phraseStart,
    lowOnset,
    pitch,
  };
}

// 雨(^あ!め)が(が)降る(^Lふる!)。{sil-m}
const SENTENCE: KeihanPitchToken[] = [
  {leadingWhitespace: '', surface: '雨', pronParts: [part('あめ', 'HL', true)]},
  {leadingWhitespace: '', surface: 'が', pronParts: [part('が', 'L')]},
  {
    leadingWhitespace: '',
    surface: '降る',
    pronParts: [part('ふる', 'LH', true, true)],
  },
  {leadingWhitespace: '', surface: '。', pronParts: [part('sil-m', '')]},
];

function render(tokens: readonly KeihanPitchToken[]): HTMLElement {
  const container = document.createElement('div');
  renderKeihanPitch(tokens, splitMoras, container);
  return container;
}

function moras(el: Element): Array<[string, string]> {
  return Array.from(el.querySelectorAll('.mecari-keihan-mora')).map((m) => [
    m.textContent ?? '',
    (m as HTMLElement).dataset['pitch'] ?? '',
  ]);
}

describe('renderKeihanPitch', () => {
  it('renders one element per token with its surface', () => {
    const container = render(SENTENCE);
    const tokens = container.querySelectorAll('.mecari-keihan-token');
    expect(tokens.length).toBe(4);
    expect(
      Array.from(tokens).map(
        (t) => t.querySelector('.mecari-keihan-token__surface')?.textContent,
      ),
    ).toEqual(['雨', 'が', '降る', '。']);
  });

  it('colours each mora by its pitch', () => {
    const [ame, ga, furu] = Array.from(
      render(SENTENCE).querySelectorAll('.mecari-keihan-token'),
    );
    expect(moras(ame)).toEqual([
      ['あ', 'H'],
      ['め', 'L'],
    ]);
    expect(moras(ga)).toEqual([['が', 'L']]);
    expect(moras(furu)).toEqual([
      ['ふ', 'L'],
      ['る', 'H'],
    ]);
    const [a, me] = Array.from(ame.querySelectorAll('.mecari-keihan-mora'));
    expect(a.classList).toContain('mecari-keihan-mora--high');
    expect(me.classList).toContain('mecari-keihan-mora--low');
  });

  it('marks phrase starts and low-onset phrases', () => {
    const [ame, ga, furu] = Array.from(
      render(SENTENCE).querySelectorAll('.mecari-keihan-token'),
    );
    expect(ame.classList).toContain('mecari-keihan-token--phrase-start');
    expect(ame.classList).not.toContain('mecari-keihan-token--low-onset');
    expect(ga.classList).not.toContain('mecari-keihan-token--phrase-start');
    expect(furu.classList).toContain('mecari-keihan-token--phrase-start');
    expect(furu.classList).toContain('mecari-keihan-token--low-onset');
  });

  it('shows no moras for tokens without an accent (pauses)', () => {
    const pause = render(SENTENCE).querySelectorAll('.mecari-keihan-token')[3];
    expect(moras(pause)).toEqual([]);
  });

  it('keeps the moras of all pron parts, splitting small kana', () => {
    const container = render([
      {
        leadingWhitespace: '',
        surface: 'ABC',
        pronParts: [
          part('えー', 'HH', true),
          part('びー', 'HH'),
          part('しー', 'HL'),
        ],
      },
      {leadingWhitespace: '', surface: '今日', pronParts: [part('きょー', 'HL', true)]},
    ]);
    const [abc, kyo] = Array.from(
      container.querySelectorAll('.mecari-keihan-token'),
    );
    expect(moras(abc).map(([m, p]) => m + p)).toEqual([
      'えH',
      'ーH',
      'びH',
      'ーH',
      'しH',
      'ーL',
    ]);
    expect(abc.querySelectorAll('.mecari-keihan-part').length).toBe(3);
    expect(moras(kyo)).toEqual([
      ['きょ', 'H'],
      ['ー', 'L'],
    ]);
  });

  it('falls back to the plain pronunciation when the moras do not match', () => {
    const container = render([
      {leadingWhitespace: '', surface: 'X', pronParts: [part('えっくす', 'HL', true)]},
    ]);
    expect(moras(container)).toEqual([]);
    const fallback = container.querySelector('.mecari-keihan-part--unaligned');
    expect(fallback?.textContent).toBe('えっくす');
    expect((fallback as HTMLElement).dataset['pitch']).toBe('HL');
  });

  it('replaces previous content', () => {
    const container = render(SENTENCE);
    renderKeihanPitch(SENTENCE.slice(0, 1), splitMoras, container);
    expect(container.querySelectorAll('.mecari-keihan-token').length).toBe(1);
  });

  it('keeps line breaks of the leading whitespace', () => {
    const container = render([
      SENTENCE[0],
      {leadingWhitespace: '\n', surface: 'が', pronParts: [part('が', 'L')]},
    ]);
    // A <br> does not break a flex row: a full-width, zero-height item does.
    expect(container.querySelectorAll('br').length).toBe(0);
    const breaks = container.querySelectorAll('.mecari-keihan-break');
    expect(breaks.length).toBe(1);
    expect(container.children[1]).toBe(breaks[0]);
  });

  it('keeps every line break of a multi-line gap', () => {
    const container = render([
      SENTENCE[0],
      {leadingWhitespace: '\n\n', surface: 'が', pronParts: [part('が', 'L')]},
    ]);
    expect(container.querySelectorAll('.mecari-keihan-break').length).toBe(2);
  });

  it('labels each part with its moras and pitch for screen readers', () => {
    const container = render([
      ...SENTENCE,
      {leadingWhitespace: '', surface: 'X', pronParts: [part('えっくす', 'HL', true)]},
    ]);
    const parts = Array.from(container.querySelectorAll('.mecari-keihan-part'));
    expect(parts.map((p) => p.getAttribute('aria-label'))).toEqual([
      'あ 高、め 低',
      'が 低',
      'ふ 低、る 高',
      'えっくす 高低',
    ]);
    for (const p of parts) {
      expect(p.getAttribute('role')).toBe('img');
    }
  });
});
