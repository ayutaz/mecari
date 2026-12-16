// Copyright 2026 The Mecari Keihan fork contributors.
// SPDX-License-Identifier: Apache-2.0

/**
 * Keihan-type (京阪式) pitch display: the moras of each token coloured by
 * their pitch (H/L, `KeihanPitchPattern`), with phrase starts and low-onset
 * (低起) phrases marked.
 */

/** Pron part with the Keihan-type fields of the analysis. */
export interface KeihanPitchPart {
  readonly pronunciation: string;
  readonly hasAccent: boolean;
  readonly phraseStart: boolean;
  // Register of the phrase the part is in.
  readonly lowOnset: boolean;
  // H/L per mora; "" for parts without an accent (such as pauses).
  readonly pitch: string;
}

/** Token for `renderKeihanPitch`. */
export interface KeihanPitchToken {
  readonly leadingWhitespace: string;
  readonly surface: string;
  readonly pronParts: readonly KeihanPitchPart[];
}

const PITCH_CLASS: Readonly<Record<string, string>> = {
  H: 'mecari-keihan-mora--high',
  L: 'mecari-keihan-mora--low',
};

// Pitch words for screen readers (the colours do not reach them).
const PITCH_WORD: Readonly<Record<string, string>> = {H: '高', L: '低'};

function pitchWord(pitch: string): string {
  return PITCH_WORD[pitch] ?? pitch;
}

function appendPart(
  doc: Document,
  target: HTMLElement,
  part: KeihanPitchPart,
  splitIntoMoras: (pron: string) => readonly string[],
): void {
  const partEl = doc.createElement('span');
  partEl.classList.add('mecari-keihan-part');
  // Read as one image: "あ 高、め 低" (the moras with their pitch).
  partEl.setAttribute('role', 'img');
  const moras = splitIntoMoras(part.pronunciation);
  if (moras.length !== part.pitch.length) {
    // The moras do not line up with the pitch: show the pronunciation as is.
    partEl.classList.add('mecari-keihan-part--unaligned');
    partEl.dataset['pitch'] = part.pitch;
    partEl.title = part.pitch;
    partEl.textContent = part.pronunciation;
    partEl.setAttribute(
      'aria-label',
      `${part.pronunciation} ${Array.from(part.pitch, pitchWord).join('')}`,
    );
    target.appendChild(partEl);
    return;
  }
  partEl.setAttribute(
    'aria-label',
    moras.map((mora, i) => `${mora} ${pitchWord(part.pitch[i])}`).join('、'),
  );
  for (let i = 0; i < moras.length; i++) {
    const pitch = part.pitch[i];
    const moraEl = doc.createElement('span');
    moraEl.classList.add('mecari-keihan-mora');
    const pitchClass = PITCH_CLASS[pitch];
    if (pitchClass !== undefined) {
      moraEl.classList.add(pitchClass);
    }
    moraEl.dataset['pitch'] = pitch;
    moraEl.textContent = moras[i];
    partEl.appendChild(moraEl);
  }
  target.appendChild(partEl);
}

function appendWhitespace(
  doc: Document,
  container: HTMLElement,
  whitespace: string,
): void {
  const lines = whitespace.split('\n');
  for (let i = 0; i < lines.length; i++) {
    if (i > 0) {
      // The container is a flex row, where a <br> does not break the line: a
      // full-width, zero-height item does (`.mecari-keihan-break`).
      const breakEl = doc.createElement('span');
      breakEl.classList.add('mecari-keihan-break');
      container.appendChild(breakEl);
    }
    if (lines[i].length > 0) {
      container.appendChild(doc.createTextNode(lines[i]));
    }
  }
}

/**
 * Renders `tokens` into `container` (replacing its children): per token, its
 * surface over its moras, each mora coloured by its pitch. Tokens starting a
 * phrase get `mecari-keihan-token--phrase-start`, and also
 * `mecari-keihan-token--low-onset` when the phrase is low-onset.
 * `splitIntoMoras` must split as the pitch counts moras (`CountMoras`); a part
 * whose moras do not match its pitch is shown unaligned.
 */
export function renderKeihanPitch(
  tokens: readonly KeihanPitchToken[],
  splitIntoMoras: (pron: string) => readonly string[],
  container: HTMLElement,
): void {
  const doc = container.ownerDocument;
  container.replaceChildren();
  for (const token of tokens) {
    appendWhitespace(doc, container, token.leadingWhitespace);
    const tokenEl = doc.createElement('span');
    tokenEl.classList.add('mecari-keihan-token');
    const accented = token.pronParts.filter((p) => p.hasAccent);
    const first = accented.length > 0 ? accented[0] : null;
    if (first !== null && first.phraseStart) {
      tokenEl.classList.add('mecari-keihan-token--phrase-start');
      if (first.lowOnset) {
        tokenEl.classList.add('mecari-keihan-token--low-onset');
      }
    }
    const surfaceEl = doc.createElement('span');
    surfaceEl.classList.add('mecari-keihan-token__surface');
    surfaceEl.textContent = token.surface;
    tokenEl.appendChild(surfaceEl);

    const morasEl = doc.createElement('span');
    morasEl.classList.add('mecari-keihan-token__moras');
    for (const part of accented) {
      if (part.pitch.length > 0) {
        appendPart(doc, morasEl, part, splitIntoMoras);
      }
    }
    tokenEl.appendChild(morasEl);
    container.appendChild(tokenEl);
  }
}
