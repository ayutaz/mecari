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

/**
 * `<ruby>` renderer for Mecari analysis tokens.
 */

/** Pronunciation comparison mode for trivial kana span detection. */
export type PronCompareMode = 'strict' | 'fuzzy' | 'custom' | 'all';

/** Rendering mode for `sil-*` pause pronunciations. */
export type PauseRenderMode = 'symbol' | 'verbatim' | 'none';

/** Options controlling `<ruby>` pronunciation and pitch-accent rendering. */
export interface RubyRenderConfig {
  readonly pronCompareMode: PronCompareMode;
  readonly vowelEqChoonpu: boolean;
  readonly haEqWa: boolean;
  readonly heEqE: boolean;
  readonly woEqO: boolean;
  readonly pauseRenderMode: PauseRenderMode;
  readonly annotateSemiotics: boolean;
  readonly displayPitchAccents: boolean;
  readonly fineGrained?: boolean;
}

/** Single subnode pronunciation part with optional pitch-accent annotation. */
export interface RubyPronPart {
  readonly pronunciation: string;
  readonly hasAccent: boolean;
  readonly phraseStart: boolean;
  readonly accentType: number;
  readonly isForeignScript?: boolean;
}

/** Single Mecari token for `<ruby>` rendering. */
export interface RubyToken {
  readonly leadingWhitespace: string;
  readonly surface: string;
  readonly normalizedSurface?: string;
  readonly origByteBegin?: number;
  readonly origByteEnd?: number;
  readonly normByteBegin?: number;
  readonly normByteEnd?: number;
  readonly isSemiotic: boolean;
  readonly pronParts: readonly RubyPronPart[];
}

/** Aligned `(text, pronunciation, isTrivial)` span from `PronAlignerData`. */
export interface AlignedPronSpan {
  readonly text: string;
  readonly pronunciation: string;
  readonly isTrivial: boolean;
  readonly isForeignScript?: boolean;
}

/**
 * Interface supplying C++ alignment and mora utilities to the DOM renderer.
 */
export interface RubyAlignmentProvider {
  readonly hasPronAligner: boolean;
  alignPronunciation(
    surface: string,
    pronunciation: string,
    config: RubyRenderConfig,
    token?: RubyToken,
  ): readonly AlignedPronSpan[];
  splitIntoMorasForRuby(pron: string): readonly string[];
  countMoras(pron: string): number;
  isSpecialPronunciation(pron: string): boolean;
  toKatakana(pron: string): string;
}

interface AccentInfo {
  readonly phraseStart: number | null;
  readonly downPitch: number;
}

const EMPTY_PRON = '∅';
const UNK_PRON = '*';

function isOmittedPronunciation(pron: string): boolean {
  return pron.length === 0 || pron === EMPTY_PRON || pron === UNK_PRON;
}

function isSpokenPronunciation(pron: string): boolean {
  return !isOmittedPronunciation(pron) && !pron.startsWith('sil-');
}

function pronPartHasPitchAccentAnnotation(
  part: RubyPronPart,
  suppressPhraseStart: boolean,
): boolean {
  const effectivePhraseStart = part.phraseStart && !suppressPhraseStart;
  return part.hasAccent && (part.accentType !== 0 || effectivePhraseStart);
}

function tokenHasPitchAccentAnnotation(
  token: RubyToken,
  suppressPhraseStartIndices: ReadonlySet<number>,
): boolean {
  return token.pronParts.some((part, index) =>
    pronPartHasPitchAccentAnnotation(
      part,
      suppressPhraseStartIndices.has(index),
    ),
  );
}

function createMarkedMoraNode(
  doc: Document,
  mora: string,
  phraseStart: boolean,
  downPitch: boolean,
): Node {
  if (!phraseStart && !downPitch) {
    return doc.createTextNode(mora);
  }
  const pitchRuby = doc.createElement('ruby');
  pitchRuby.classList.add('ruby-mecari__pitch');
  if (phraseStart) {
    const startRt = doc.createElement('rt');
    startRt.classList.add('ruby-mecari__pitch__phrase-start');
    startRt.textContent = '/';
    pitchRuby.appendChild(startRt);
  }
  pitchRuby.appendChild(doc.createTextNode(mora));
  if (downPitch) {
    const downRt = doc.createElement('rt');
    downRt.classList.add('ruby-mecari__pitch__down-pitch');
    downRt.textContent = '↓';
    pitchRuby.appendChild(downRt);
  }
  return pitchRuby;
}

function formatPauseText(pron: string, mode: PauseRenderMode): string {
  switch (mode) {
    case 'none':
      return '';
    case 'symbol':
      return '⏸️';
    case 'verbatim':
      return pron;
    default: {
      const exhaustiveCheck: never = mode;
      return exhaustiveCheck;
    }
  }
}

function appendFormattedPronunciation(
  doc: Document,
  target: Node,
  pron: string,
  accent: AccentInfo | null,
  pauseRenderMode: PauseRenderMode,
  useKatakana: boolean,
  provider: RubyAlignmentProvider,
): void {
  if (isOmittedPronunciation(pron)) {
    return;
  }
  if (pron.startsWith('sil-')) {
    const pauseText = formatPauseText(pron, pauseRenderMode);
    if (pauseText.length > 0) {
      target.appendChild(doc.createTextNode(pauseText));
    }
    return;
  }
  const displayPron = useKatakana ? provider.toKatakana(pron) : pron;
  if (accent === null) {
    target.appendChild(doc.createTextNode(displayPron));
    return;
  }
  const moras = provider.splitIntoMorasForRuby(displayPron);
  for (let i = 0; i < moras.length; i++) {
    const isPhraseStart =
      accent.phraseStart !== null && i === accent.phraseStart;
    const isDownPitch = accent.downPitch > 0 && i + 1 === accent.downPitch;
    target.appendChild(
      createMarkedMoraNode(doc, moras[i], isPhraseStart, isDownPitch),
    );
  }
}

function appendRubyPair(
  doc: Document,
  rubyEl: HTMLElement,
  text: string,
  rtContent: DocumentFragment | null,
): void {
  if (text.length > 0) {
    rubyEl.appendChild(doc.createTextNode(text));
  }
  const hasVisibleAnnotation = rtContent !== null && rtContent.hasChildNodes();
  const rtEl = doc.createElement('rt');
  if (hasVisibleAnnotation) {
    const openRp = doc.createElement('rp');
    openRp.textContent = '(';
    rubyEl.appendChild(openRp);

    rtEl.appendChild(rtContent);
    rubyEl.appendChild(rtEl);

    const closeRp = doc.createElement('rp');
    closeRp.textContent = ')';
    rubyEl.appendChild(closeRp);
  } else {
    rubyEl.appendChild(rtEl);
  }
}

function appendWholeTextToken(
  doc: Document,
  rubyEl: HTMLElement,
  token: RubyToken,
  config: RubyRenderConfig,
  provider: RubyAlignmentProvider,
  suppressPhraseStartIndices: ReadonlySet<number>,
  wholeSpanIsForeign?: boolean,
): void {
  const rtFrag = doc.createDocumentFragment();
  for (let i = 0; i < token.pronParts.length; i++) {
    const pronPart = token.pronParts[i];
    if (isOmittedPronunciation(pronPart.pronunciation)) {
      continue;
    }
    const useKatakana =
      !token.isSemiotic &&
      Boolean(pronPart.isForeignScript ?? wholeSpanIsForeign);
    let accentInfo: AccentInfo | null = null;
    if (config.displayPitchAccents && pronPart.hasAccent) {
      const effectivePhraseStart =
        pronPart.phraseStart && !suppressPhraseStartIndices.has(i);
      accentInfo = {
        phraseStart: effectivePhraseStart ? 0 : null,
        downPitch: pronPart.accentType,
      };
    }
    const partFrag = doc.createDocumentFragment();
    appendFormattedPronunciation(
      doc,
      partFrag,
      pronPart.pronunciation,
      accentInfo,
      config.pauseRenderMode,
      useKatakana,
      provider,
    );
    if (partFrag.hasChildNodes()) {
      if (rtFrag.hasChildNodes()) {
        rtFrag.appendChild(doc.createTextNode(' '));
      }
      rtFrag.appendChild(partFrag);
    }
  }
  appendRubyPair(doc, rubyEl, token.surface, rtFrag);
}

function appendWhitespaceNodes(
  doc: Document,
  container: Node,
  whitespace: string,
): void {
  if (whitespace.length === 0) {
    return;
  }
  const parts = whitespace.split('\n');
  for (let i = 0; i < parts.length; i++) {
    if (i > 0) {
      container.appendChild(doc.createElement('br'));
    }
    if (parts[i].length > 0) {
      container.appendChild(doc.createTextNode(parts[i]));
    }
  }
}

function appendTextToken(
  doc: Document,
  rubyEl: HTMLElement,
  token: RubyToken,
  config: RubyRenderConfig,
  provider: RubyAlignmentProvider,
  suppressPhraseStartIndices: ReadonlySet<number>,
): void {
  const fineGrained = config.fineGrained ?? true;
  const showAll = config.pronCompareMode === 'all';
  if (
    (showAll && !fineGrained) ||
    !provider.hasPronAligner ||
    token.pronParts.length === 0 ||
    token.pronParts.some((part) =>
      provider.isSpecialPronunciation(part.pronunciation),
    )
  ) {
    appendWholeTextToken(
      doc,
      rubyEl,
      token,
      config,
      provider,
      suppressPhraseStartIndices,
    );
    return;
  }

  const concatenatedPron = token.pronParts
    .map((part) => part.pronunciation)
    .join('');
  const spans = provider.alignPronunciation(
    token.surface,
    concatenatedPron,
    config,
    token,
  );

  if (spans.length === 0) {
    appendWholeTextToken(
      doc,
      rubyEl,
      token,
      config,
      provider,
      suppressPhraseStartIndices,
    );
    return;
  }

  if (spans.length === 1) {
    if (
      !showAll &&
      spans[0].isTrivial &&
      (!config.displayPitchAccents ||
        !tokenHasPitchAccentAnnotation(token, suppressPhraseStartIndices))
    ) {
      appendRubyPair(doc, rubyEl, token.surface, null);
    } else {
      appendWholeTextToken(
        doc,
        rubyEl,
        token,
        config,
        provider,
        suppressPhraseStartIndices,
        spans[0].isForeignScript,
      );
    }
    return;
  }

  let subnodeI = 0;
  let subnodePronPos = 0;

  let spansI = 0;
  let remainingPron = spans[0].pronunciation;
  let isTrivial = spans[0].isTrivial;
  let spanSlices: Array<{pron: string; accentInfo: AccentInfo | null}> = [];

  const flushCurrentSpan = (): void => {
    const span = spans[spansI];
    const spanText = span.text;
    const hasSpanAccent = spanSlices.some((s) => s.accentInfo !== null);
    if (!showAll && isTrivial && !hasSpanAccent) {
      appendRubyPair(doc, rubyEl, spanText, null);
    } else {
      const useKatakana = !token.isSemiotic && Boolean(span.isForeignScript);
      const spanRtFrag = doc.createDocumentFragment();
      for (const slice of spanSlices) {
        if (isOmittedPronunciation(slice.pron) && slice.accentInfo === null) {
          continue;
        }
        const partFrag = doc.createDocumentFragment();
        appendFormattedPronunciation(
          doc,
          partFrag,
          slice.pron,
          slice.accentInfo,
          config.pauseRenderMode,
          useKatakana,
          provider,
        );
        if (partFrag.hasChildNodes()) {
          if (spanRtFrag.hasChildNodes()) {
            spanRtFrag.appendChild(doc.createTextNode(' '));
          }
          spanRtFrag.appendChild(partFrag);
        }
      }
      appendRubyPair(
        doc,
        rubyEl,
        spanText,
        spanRtFrag.hasChildNodes() ? spanRtFrag : null,
      );
    }
    spanSlices = [];
  };

  while (true) {
    const pronPart = token.pronParts[subnodeI];
    const availableSubnodePron = pronPart.pronunciation.length - subnodePronPos;
    const sliceLen = Math.min(remainingPron.length, availableSubnodePron);
    const pron = remainingPron.slice(0, sliceLen);

    let accentInfo: AccentInfo | null = null;
    if (config.displayPitchAccents && pronPart.hasAccent) {
      const renderedMoras = provider.countMoras(
        pronPart.pronunciation.slice(0, subnodePronPos),
      );
      const phraseStart =
        pronPart.phraseStart &&
        !suppressPhraseStartIndices.has(subnodeI) &&
        renderedMoras === 0;
      const sliceMoras = provider.countMoras(pron);
      if (
        phraseStart ||
        (renderedMoras < pronPart.accentType &&
          renderedMoras + sliceMoras >= pronPart.accentType)
      ) {
        accentInfo = {
          phraseStart: phraseStart ? 0 : null,
          downPitch:
            pronPart.accentType > renderedMoras
              ? pronPart.accentType - renderedMoras
              : 0,
        };
      }
    }

    spanSlices.push({pron, accentInfo});

    subnodePronPos += pron.length;
    remainingPron = remainingPron.slice(pron.length);
    if (remainingPron.length === 0) {
      flushCurrentSpan();
      spansI++;
      if (spansI === spans.length) {
        break;
      }
      remainingPron = spans[spansI].pronunciation;
      isTrivial = spans[spansI].isTrivial;
    }

    if (subnodePronPos === pronPart.pronunciation.length) {
      subnodeI++;
      subnodePronPos = 0;
      if (subnodeI === token.pronParts.length) {
        if (spanSlices.length > 0) {
          flushCurrentSpan();
        }
        break;
      }
    }
  }
}

/**
 * Renders `tokens` as safe `<ruby class="ruby-mecari" lang="ja">` DOM elements
 * inside `container`, clearing any previous children.
 */
export function renderTokensToRubyDom(
  tokens: readonly RubyToken[],
  config: RubyRenderConfig,
  provider: RubyAlignmentProvider,
  container: HTMLElement,
  trailingWhitespace = '',
): void {
  const doc = container.ownerDocument;
  const fragment = doc.createDocumentFragment();

  let hasSpokenPronOnLine = false;
  for (const token of tokens) {
    if (token.leadingWhitespace.includes('\n')) {
      hasSpokenPronOnLine = false;
    }
    const suppressPhraseStartIndices = new Set<number>();
    for (let i = 0; i < token.pronParts.length; i++) {
      if (!isSpokenPronunciation(token.pronParts[i].pronunciation)) {
        continue;
      }
      if (!hasSpokenPronOnLine) {
        suppressPhraseStartIndices.add(i);
        hasSpokenPronOnLine = true;
      }
    }
    appendWhitespaceNodes(doc, fragment, token.leadingWhitespace);
    const rubyEl = doc.createElement('ruby');
    rubyEl.classList.add('ruby-mecari');
    rubyEl.lang = 'ja';
    if (token.isSemiotic && !config.annotateSemiotics) {
      appendRubyPair(doc, rubyEl, token.surface, null);
    } else {
      appendTextToken(
        doc,
        rubyEl,
        token,
        config,
        provider,
        suppressPhraseStartIndices,
      );
    }
    fragment.appendChild(rubyEl);
  }

  appendWhitespaceNodes(doc, fragment, trailingWhitespace);
  container.replaceChildren(fragment);
}

function escapeHtml(text: string): string {
  return text
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

function serializeRtInnerHtml(rtEl: Element): string {
  let out = '';
  for (let child = rtEl.firstChild; child !== null; child = child.nextSibling) {
    if (child.nodeType === Node.TEXT_NODE) {
      out += escapeHtml(child.nodeValue ?? '');
    } else if (child.nodeType === Node.ELEMENT_NODE) {
      const childEl = child as Element;
      if (childEl.classList.contains('ruby-mecari__pitch')) {
        for (
          let sub = childEl.firstChild;
          sub !== null;
          sub = sub.nextSibling
        ) {
          if (sub.nodeType === Node.TEXT_NODE) {
            out += escapeHtml(sub.nodeValue ?? '');
          } else if (sub.nodeType === Node.ELEMENT_NODE) {
            const subEl = sub as Element;
            const marker = escapeHtml(subEl.textContent ?? '');
            out += `<span style="color:#c2410c;font-size:82%;font-weight:700">${marker}</span>`;
          }
        }
      } else {
        out += escapeHtml(childEl.textContent ?? '');
      }
    }
  }
  return out;
}

function serializeRubyTokenHtml(rubyEl: Element): string {
  const segments: Array<{base: string; rtHtml: string}> = [];
  let pendingBase = '';

  for (
    let child = rubyEl.firstChild;
    child !== null;
    child = child.nextSibling
  ) {
    if (child.nodeType === Node.TEXT_NODE) {
      pendingBase += child.nodeValue ?? '';
    } else if (child.nodeType === Node.ELEMENT_NODE) {
      const childEl = child as Element;
      if (childEl.tagName === 'RP') {
        continue;
      }
      if (childEl.tagName === 'RT') {
        const rtHtml = serializeRtInnerHtml(childEl);
        segments.push({base: pendingBase, rtHtml});
        pendingBase = '';
      }
    }
  }

  let html = '';
  for (const seg of segments) {
    const escapedBase = escapeHtml(seg.base);
    if (seg.rtHtml.length > 0) {
      html += `<ruby>${escapedBase}<rp>(</rp><rt>${seg.rtHtml}</rt><rp>)</rp></ruby>`;
    } else {
      html += escapedBase;
    }
  }
  if (pendingBase.length > 0) {
    html += escapeHtml(pendingBase);
  }
  return html;
}

/**
 * Serializes a rendered `<mecari-ruby>` (or ruby DOM container) into portable
 * `<span lang="ja">...</span>` HTML suitable for `text/html` clipboard copy,
 * omitting internal demo CSS classes and empty `<rt>` tags.
 */
export function rubyDomToClipboardHtml(container: Node): string {
  let inner = '';
  for (
    let child = container.firstChild;
    child !== null;
    child = child.nextSibling
  ) {
    if (child.nodeType === Node.TEXT_NODE) {
      inner += escapeHtml(child.nodeValue ?? '');
    } else if (child.nodeType === Node.ELEMENT_NODE) {
      const el = child as Element;
      if (el.tagName === 'BR') {
        inner += '<br>';
      } else if (el.tagName === 'RUBY') {
        inner += serializeRubyTokenHtml(el);
      } else {
        inner += escapeHtml(el.textContent ?? '');
      }
    }
  }
  return `<span lang="ja">${inner}</span>`;
}

/**
 * Extracts plain text from a rendered `<mecari-ruby>` (or ruby DOM container),
 * preserving `<rp>(</rp><rt>...</rt><rp>)</rp>` annotations and converting
 * `<br>` line breaks into `"\n"`.
 */
export function rubyDomToPlainText(container: Node): string {
  let out = '';
  const walk = (node: Node): void => {
    if (node.nodeType === Node.TEXT_NODE) {
      out += node.nodeValue ?? '';
      return;
    }
    if (node.nodeType === Node.ELEMENT_NODE) {
      const el = node as Element;
      if (el.tagName === 'BR') {
        out += '\n';
        return;
      }
      for (
        let child = el.firstChild;
        child !== null;
        child = child.nextSibling
      ) {
        walk(child);
      }
    }
  };
  for (
    let child = container.firstChild;
    child !== null;
    child = child.nextSibling
  ) {
    walk(child);
  }
  return out;
}
