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

import 'subako_nlp/text_lattice/webcomponents/subako_nlp_text_lattice/subako-nlp-text-lattice';
import './mecari-ruby';

import {MecariRuby} from './mecari-ruby';
import {
  AlignedPronSpan,
  PauseRenderMode,
  PronCompareMode,
  RubyAlignmentProvider,
  RubyPronPart,
  RubyRenderConfig,
  RubyToken,
} from './ruby_renderer';

declare interface EmbindHandle {
  delete(): void;
}

declare interface WasmStatus extends EmbindHandle {
  readonly ok: boolean;
  readonly message: string;
}

declare interface WasmStatusOr<T> extends EmbindHandle {
  readonly ok: boolean;
  readonly status: WasmStatus;
  readonly value: T;
}

declare interface WasmVector<T> extends EmbindHandle {
  size(): number;
  get(index: number): T;
}

declare interface WasmIcuEditsIterator extends EmbindHandle {
  next(): WasmStatusOr<boolean>;
  hasChange(): boolean;
  sourceIndex(): number;
  oldLength(): number;
  destinationIndex(): number;
  newLength(): number;
}

declare interface WasmIcuEdits extends EmbindHandle {
  getFineIterator(): WasmIcuEditsIterator;
}

declare interface WasmPronPart {
  readonly pronunciation: string;
  readonly hasAccent: boolean;
  readonly phraseStart: boolean;
  readonly accentType: number;
  readonly isForeignScript: boolean;
}

declare interface WasmToken extends EmbindHandle {
  readonly leadingWhitespace: string;
  readonly surface: string;
  readonly normalizedSurface: string;
  readonly origByteBegin: number;
  readonly origByteEnd: number;
  readonly normByteBegin: number;
  readonly normByteEnd: number;
  readonly isSemiotic: boolean;
  readonly pronParts: WasmVector<WasmPronPart>;
}

declare interface WasmAnalysisResult extends EmbindHandle {
  readonly normalizedText: string;
  readonly normalizationEdits: WasmIcuEdits;
  readonly hasNormalizationChanges: boolean;
  readonly hasPitchAccent: boolean;
  readonly tokens: WasmVector<WasmToken>;
  readonly trailingWhitespace: string;
  readonly latticeJson: string;
  readonly accentLatticeJson: string;
}

declare interface WasmAlignedSpan {
  readonly text: string;
  readonly pronunciation: string;
  readonly isTrivial: boolean;
  readonly isForeignScript: boolean;
}

declare interface WasmPronCompareModeValue {}

declare interface WasmPronCompareModeEnum {
  readonly STRICT: WasmPronCompareModeValue;
  readonly FUZZY: WasmPronCompareModeValue;
  readonly CUSTOM: WasmPronCompareModeValue;
}

declare interface WasmPronCompareOptions {
  mode: WasmPronCompareModeValue;
  vowelEqChoonpu: boolean;
  haEqWa: boolean;
  heEqE: boolean;
  woEqO: boolean;
  fineGrained: boolean;
  mergeTrivialSpans: boolean;
  isSemiotic: boolean;
}

declare interface WasmStreamingXzDecompressor extends EmbindHandle {
  feedChunkPtr(ptr: number, len: number): WasmStatus;
}

declare interface WasmStreamingXzDecompressorConstructor {
  new (): WasmStreamingXzDecompressor;
}

declare interface WasmMecariEngine extends EmbindHandle {
  loadModelFromDecompressor(
    modelId: string,
    decompressor: WasmStreamingXzDecompressor,
  ): WasmStatus;
  loadPronAlignerBytesPtr(ptr: number, len: number): WasmStatus;
  hasModel(modelId: string): boolean;
  hasPronAligner(): boolean;
  analyze(modelId: string, rawInput: string): WasmStatusOr<WasmAnalysisResult>;
  alignPronunciation(
    surface: string,
    pronunciation: string,
    options: WasmPronCompareOptions,
  ): WasmStatusOr<WasmVector<WasmAlignedSpan>>;
  alignTokenPronunciation(
    rawInput: string,
    normalizationEdits: WasmIcuEdits,
    origByteBegin: number,
    origByteEnd: number,
    normalizedSurface: string,
    normByteBegin: number,
    pronunciation: string,
    options: WasmPronCompareOptions,
  ): WasmStatusOr<WasmVector<WasmAlignedSpan>>;
}

declare interface WasmMecariEngineConstructor {
  new (): WasmMecariEngine;
  splitIntoMorasForRuby(pron: string): WasmVector<string>;
  countMoras(pron: string): number;
  isSpecialPronunciation(pron: string): boolean;
  toKatakana(pron: string): string;
}

declare interface MecariWasmModule {
  HEAPU8: Uint8Array;
  AllocBuffer(size: number): number;
  FreeBuffer(ptr: number): void;
  PronCompareMode: WasmPronCompareModeEnum;
  StreamingXzDecompressor: WasmStreamingXzDecompressorConstructor;
  MecariWebDemoEngine: WasmMecariEngineConstructor;
}

declare function loadMecariWasm(options?: object): Promise<MecariWasmModule>;

interface ModelSpec {
  readonly id: string;
  readonly filename: string;
  readonly label: string;
  readonly description: string;
}

const MODELS: readonly ModelSpec[] = [
  {
    id: 'mecari_readings',
    filename: 'mecari_readings.bin.xz',
    label: 'Readings',
    description: 'Readings, e.g. 東京 → とうきょう',
  },
  {
    id: 'mecari_readings_pitch',
    filename: 'mecari_readings_pitch.bin.xz',
    label: 'Readings + Pitch',
    description: 'Readings with pitch accent, e.g. 東京都 → ^とうきょ!うと',
  },
  {
    id: 'mecari_prons',
    filename: 'mecari_prons.bin.xz',
    label: 'Pronunciations',
    description: 'Pronunciations, e.g. 東京 → とーきょー',
  },
  {
    id: 'mecari_prons_pitch',
    filename: 'mecari_prons_pitch.bin.xz',
    label: 'Pronunciations + Pitch',
    description:
      'Pronunciations with pitch accent, e.g. 東京都 → ^とーきょ!ーと',
  },
  {
    id: 'mecari_tenji',
    filename: 'mecari_tenji.bin.xz',
    label: 'Tenji',
    description: 'Kana for Japanese Braille (点字) conversion',
  },
];

const DEFAULT_MODEL_ID = 'mecari_readings';
const PRON_ALIGNER_FILENAME = 'mecari_pron_aligner.bin';
const MODEL_CACHE_NAME = 'mecari-models-v1';

const textEncoder = new TextEncoder();
const textDecoder = new TextDecoder();

function formatMegabytes(bytes: number): string {
  return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
}

function getValidatedModelsBaseUrl(): string | null {
  const params = new URLSearchParams(window.location.search);
  const raw = params.get('models_base_url');
  if (!raw) {
    return null;
  }
  const resolved = new URL(raw, window.location.href);
  if (resolved.protocol !== 'http:' && resolved.protocol !== 'https:') {
    throw new Error(
      `Unsupported protocol for models_base_url: ${resolved.protocol}`,
    );
  }
  const href = resolved.href;
  return href.endsWith('/') ? href : `${href}/`;
}

function resolveModelAssetUrl(filename: string): string {
  const customBase = getValidatedModelsBaseUrl();
  if (customBase !== null) {
    return new URL(filename, customBase).href;
  }
  return new URL(`models/${filename}`, window.location.href).href;
}

async function openModelCache(): Promise<Cache | null> {
  if (typeof window === 'undefined' || !('caches' in window)) {
    return null;
  }
  try {
    return await window.caches.open(MODEL_CACHE_NAME);
  } catch {
    return null;
  }
}

function isCachedResponseFresh(cached: Response, headResp: Response): boolean {
  const cachedEtag = cached.headers.get('ETag');
  const liveEtag = headResp.headers.get('ETag');
  if (cachedEtag !== null && liveEtag !== null) {
    return cachedEtag === liveEtag;
  }
  const cachedLastMod = cached.headers.get('Last-Modified');
  const liveLastMod = headResp.headers.get('Last-Modified');
  if (cachedLastMod !== null && liveLastMod !== null) {
    const cachedLen = cached.headers.get('Content-Length');
    const liveLen = headResp.headers.get('Content-Length');
    return (
      cachedLastMod === liveLastMod &&
      (cachedLen === null || liveLen === null || cachedLen === liveLen)
    );
  }
  return false;
}

interface OpenedAssetResponse {
  readonly response: Response;
  readonly cacheDone: Promise<void>;
}

async function openAssetResponse(
  filename: string,
): Promise<OpenedAssetResponse> {
  const url = resolveModelAssetUrl(filename);
  const cache = await openModelCache();
  let cached: Response | null = null;
  if (cache !== null) {
    try {
      cached = (await cache.match(url)) ?? null;
    } catch {
      cached = null;
    }
  }

  if (cached !== null) {
    try {
      const headResp = await fetch(url, {method: 'HEAD', cache: 'no-store'});
      if (headResp.ok && isCachedResponseFresh(cached, headResp)) {
        return {response: cached, cacheDone: Promise.resolve()};
      }
    } catch {
      // Offline: serve the previously cached model response.
      return {response: cached, cacheDone: Promise.resolve()};
    }
  }

  let response: Response;
  try {
    response = await fetch(url, {cache: 'no-store'});
  } catch (err: unknown) {
    if (cached !== null) {
      return {response: cached, cacheDone: Promise.resolve()};
    }
    throw err;
  }
  if (!response.ok) {
    const statusDetail = response.statusText
      ? `${response.status} (${response.statusText})`
      : `${response.status}`;
    throw new Error(
      `Model asset "${filename}" was not found at ${url} (HTTP ${
        statusDetail
      }).`,
    );
  }
  const cacheDone =
    cache !== null
      ? cache.put(url, response.clone()).catch(() => {})
      : Promise.resolve();
  return {response, cacheDone};
}

function registerServiceWorker(): void {
  if (!window.isSecureContext || !('serviceWorker' in navigator)) {
    return;
  }
  void navigator.serviceWorker.register('./sw.js').catch(() => {});
}

function setupTooltipAnchor(anchor: HTMLElement): void {
  const tooltip = anchor.querySelector<HTMLElement>('.mecari-tooltip');
  const clampToViewport = (): void => {
    if (!tooltip) {
      return;
    }
    tooltip.style.setProperty('--tooltip-shift-x', '0px');
    const rect = tooltip.getBoundingClientRect();
    if (rect.width === 0) {
      return;
    }
    const margin = 8;
    let shiftX = 0;
    if (rect.left < margin) {
      shiftX = margin - rect.left;
    } else if (rect.right > window.innerWidth - margin) {
      shiftX = window.innerWidth - margin - rect.right;
    }
    if (shiftX !== 0) {
      tooltip.style.setProperty('--tooltip-shift-x', `${Math.round(shiftX)}px`);
    }
  };
  anchor.addEventListener('pointerenter', clampToViewport);
  anchor.addEventListener('focusin', clampToViewport);
  anchor.addEventListener('keydown', (event: KeyboardEvent) => {
    if (event.key === 'Escape') {
      anchor.classList.add('is-dismissed');
    }
  });
  anchor.addEventListener('pointerleave', () => {
    anchor.classList.remove('is-dismissed');
  });
  anchor.addEventListener('focusout', () => {
    anchor.classList.remove('is-dismissed');
  });
}

function withWasmBytes<T>(
  wasmModule: MecariWasmModule,
  bytes: Uint8Array,
  fn: (ptr: number, len: number) => T,
): T {
  const ptr = wasmModule.AllocBuffer(bytes.byteLength);
  if (!ptr) {
    throw new Error(
      `Out of WebAssembly memory allocating ${bytes.byteLength} bytes.`,
    );
  }
  try {
    wasmModule.HEAPU8.set(bytes, ptr);
    return fn(ptr, bytes.byteLength);
  } finally {
    wasmModule.FreeBuffer(ptr);
  }
}

function checkWasmStatus(status: WasmStatus, context: string): void {
  try {
    if (!status.ok) {
      throw new Error(`${context}: ${status.message}`);
    }
  } finally {
    status.delete();
  }
}

interface ProgressPresenter {
  show(message: string, fraction: number | null): void;
  setReady(spec: ModelSpec): void;
}

async function readResponseWithProgress(
  response: Response,
  label: string,
  progress: ProgressPresenter,
  onChunk: (chunk: Uint8Array) => void,
): Promise<void> {
  const contentLengthHeader = response.headers.get('Content-Length');
  const totalBytes =
    contentLengthHeader !== null && contentLengthHeader.trim() !== ''
      ? Number(contentLengthHeader)
      : 0;
  const hasValidTotal = Number.isInteger(totalBytes) && totalBytes > 0;

  if (!response.body) {
    progress.show(`Downloading ${label}…`, null);
    const buf = new Uint8Array(await response.arrayBuffer());
    onChunk(buf);
    return;
  }

  const reader = response.body.getReader();
  let receivedBytes = 0;
  progress.show(
    hasValidTotal
      ? `Downloading ${label}… 0.0 / ${formatMegabytes(totalBytes)} (0%)`
      : `Downloading ${label}…`,
    hasValidTotal ? 0 : null,
  );

  while (true) {
    const {done, value} = await reader.read();
    if (done) {
      break;
    }
    if (value && value.byteLength > 0) {
      receivedBytes += value.byteLength;
      onChunk(value);
      if (hasValidTotal) {
        const fraction = Math.min(1, receivedBytes / totalBytes);
        const pct = Math.round(fraction * 100);
        progress.show(
          `Loading ${label}… ${formatMegabytes(receivedBytes)} / ${formatMegabytes(
            totalBytes,
          )} (${pct}%)`,
          fraction,
        );
      } else {
        progress.show(
          `Loading ${label}… ${formatMegabytes(receivedBytes)}`,
          null,
        );
      }
    }
  }
}

function createNormalizationTableElements(
  doc: Document,
): [HTMLTableElement, HTMLTableRowElement, HTMLTableRowElement] {
  const table = doc.createElement('table');
  table.classList.add('mecari-norm-table');

  const rowOriginal = doc.createElement('tr');
  const thOrig = doc.createElement('th');
  thOrig.scope = 'row';
  thOrig.classList.add('mecari-norm-table__row-header');
  thOrig.textContent = 'Original';
  rowOriginal.appendChild(thOrig);

  const rowNormalized = doc.createElement('tr');
  const thNorm = doc.createElement('th');
  thNorm.scope = 'row';
  thNorm.classList.add('mecari-norm-table__row-header');
  thNorm.textContent = 'Normalized';
  rowNormalized.appendChild(thNorm);

  table.appendChild(rowOriginal);
  table.appendChild(rowNormalized);
  return [table, rowOriginal, rowNormalized];
}

interface NormalizationEditSpan {
  readonly hasChange: boolean;
  readonly sourceIndex: number;
  readonly oldLength: number;
  readonly destinationIndex: number;
  readonly newLength: number;
}

interface CachedInternalsData {
  readonly rawInput: string;
  readonly normalizedText: string;
  readonly hasNormalizationChanges: boolean;
  readonly editSpans: readonly NormalizationEditSpan[];
  readonly changeCount: number;
  readonly hasPitchAccent: boolean;
  readonly latticeJson: string;
  readonly accentLatticeJson: string;
}

/**
 * Extracts lightweight JS edit spans from an Embind `icu::Edits` handle so the
 * WASM `Edits` object can be deleted immediately while deferring DOM table
 * construction until the user expands Analysis Internals.
 */
function extractNormalizationEditSpans(
  edits: WasmIcuEdits,
  onError: (msg: string) => void,
): {spans: NormalizationEditSpan[]; changeCount: number} {
  const iterator = edits.getFineIterator();
  const spans: NormalizationEditSpan[] = [];
  let changeCount = 0;
  try {
    while (true) {
      const step = iterator.next();
      try {
        if (!step.ok) {
          const status = step.status;
          try {
            onError(`Failed to iterate normalization edits: ${status.message}`);
          } finally {
            status.delete();
          }
          return {spans: [], changeCount: 0};
        }
        if (!step.value) {
          break;
        }
        const hasChange = Boolean(iterator.hasChange());
        if (hasChange) {
          changeCount++;
        }
        spans.push({
          hasChange,
          sourceIndex: iterator.sourceIndex(),
          oldLength: iterator.oldLength(),
          destinationIndex: iterator.destinationIndex(),
          newLength: iterator.newLength(),
        });
      } finally {
        step.delete();
      }
    }
  } finally {
    iterator.delete();
  }
  return {spans, changeCount};
}

/**
 * Renders a self-explanatory 2-row normalization alignment table (`Original`
 * top row, `Normalized` bottom row, `rowSpan = 2` for unchanged spans).
 */
function renderNormalizationAlignmentFromSpans(
  inputUtf8: Uint8Array,
  editSpans: readonly NormalizationEditSpan[],
  outputUtf8: Uint8Array,
  container: HTMLElement,
): void {
  const doc = container.ownerDocument;
  const wrapper = doc.createElement('div');
  wrapper.classList.add('mecari-norm-stack');

  let [table, rowOriginal, rowNormalized] =
    createNormalizationTableElements(doc);

  const addUnchanged = (utf8: Uint8Array): void => {
    const newlineIndex = utf8.findIndex((c) => c === 10 /* \n */);
    if (newlineIndex !== -1) {
      if (newlineIndex !== 0) {
        const td = doc.createElement('td');
        td.rowSpan = 2;
        td.classList.add('mecari-norm-table__unchanged');
        td.textContent = textDecoder.decode(utf8.subarray(0, newlineIndex));
        rowOriginal.appendChild(td);
      }
      wrapper.appendChild(table);
      [table, rowOriginal, rowNormalized] =
        createNormalizationTableElements(doc);
      if (newlineIndex + 1 !== utf8.length) {
        addUnchanged(utf8.subarray(newlineIndex + 1));
      }
    } else {
      const td = doc.createElement('td');
      td.rowSpan = 2;
      td.classList.add('mecari-norm-table__unchanged');
      td.textContent = textDecoder.decode(utf8);
      rowOriginal.appendChild(td);
    }
  };

  for (const span of editSpans) {
    if (span.hasChange) {
      const origTd = doc.createElement('td');
      origTd.classList.add('mecari-norm-table__changed-orig');
      origTd.textContent = textDecoder.decode(
        inputUtf8.subarray(span.sourceIndex, span.sourceIndex + span.oldLength),
      );
      const normTd = doc.createElement('td');
      normTd.classList.add('mecari-norm-table__changed-norm');
      normTd.textContent = textDecoder.decode(
        outputUtf8.subarray(
          span.destinationIndex,
          span.destinationIndex + span.newLength,
        ),
      );
      rowOriginal.appendChild(origTd);
      rowNormalized.appendChild(normTd);
    } else {
      addUnchanged(
        inputUtf8.subarray(span.sourceIndex, span.sourceIndex + span.oldLength),
      );
    }
  }
  wrapper.appendChild(table);
  container.replaceChildren(wrapper);
}

function getSelectedModelId(form: HTMLFormElement): string {
  const formData = new FormData(form);
  const raw = formData.get('model');
  if (typeof raw === 'string' && MODELS.some((m) => m.id === raw)) {
    return raw;
  }
  return DEFAULT_MODEL_ID;
}

function setSelectedModelId(form: HTMLFormElement, modelId: string): void {
  const radios = form.querySelectorAll<HTMLInputElement>(
    'input[type="radio"][name="model"]',
  );
  for (const radio of Array.from(radios)) {
    radio.checked = radio.value === modelId;
  }
}

function readRubyRenderConfig(
  form: HTMLFormElement,
  showSemiotics: boolean,
  fineGrained: boolean,
  showPitchAccents: boolean,
  modelHasPitchAccent: boolean,
): RubyRenderConfig {
  const formData = new FormData(form);
  const rawPronMode = formData.get('ruby_prons');
  const vowelEqChoonpu = formData.get('ruby_vowel_eq_choonpu') === '1';
  const haEqWa = formData.get('ruby_ha_eq_wa') === '1';
  const heEqE = formData.get('ruby_he_eq_e') === '1';
  const woEqO = formData.get('ruby_wo_eq_o') === '1';

  let pronCompareMode: PronCompareMode = 'strict';
  if (rawPronMode === 'fuzzy') {
    pronCompareMode = 'fuzzy';
  } else if (rawPronMode === 'all') {
    pronCompareMode = 'all';
  } else if (vowelEqChoonpu || haEqWa || heEqE || woEqO) {
    pronCompareMode = 'custom';
  }

  const rawPauseMode = formData.get('ruby_pauses');
  let pauseRenderMode: PauseRenderMode = 'none';
  if (rawPauseMode === 'symbol' || rawPauseMode === 'verbatim') {
    pauseRenderMode = rawPauseMode;
  }

  return {
    pronCompareMode,
    vowelEqChoonpu,
    haEqWa,
    heEqE,
    woEqO,
    pauseRenderMode,
    annotateSemiotics: showSemiotics,
    displayPitchAccents: modelHasPitchAccent && showPitchAccents,
    fineGrained,
  };
}

function populateFormFromUrl(
  form: HTMLFormElement,
  showSemioticsCheckbox: HTMLInputElement,
  fineAlignCheckbox: HTMLInputElement,
  showPitchCheckbox: HTMLInputElement,
  onOpenEquivalences: () => void,
): {showInternals: boolean} {
  const params = new URLSearchParams(window.location.search);
  for (const element of Array.from(form.elements)) {
    if (
      !(
        element instanceof HTMLInputElement ||
        element instanceof HTMLSelectElement ||
        element instanceof HTMLTextAreaElement
      )
    ) {
      continue;
    }
    if (!element.name || !params.has(element.name)) {
      continue;
    }
    const val = params.get(element.name) ?? '';
    if (element instanceof HTMLInputElement && element.type === 'checkbox') {
      element.checked = val === element.value || val === '1' || val === 'true';
    } else if (
      element instanceof HTMLInputElement &&
      element.type === 'radio'
    ) {
      element.checked = element.value === val;
    } else if (element instanceof HTMLSelectElement) {
      if (Array.from(element.options).some((opt) => opt.value === val)) {
        element.value = val;
      }
    } else {
      element.value = val;
    }
  }

  const hideSemioticsParam = params.get('ruby_hide_semiotics');
  const legacySemioticsParam = params.get('ruby_semiotics');
  showSemioticsCheckbox.checked =
    hideSemioticsParam !== '1' &&
    hideSemioticsParam !== 'true' &&
    legacySemioticsParam !== 'unannotated' &&
    legacySemioticsParam !== '0' &&
    legacySemioticsParam !== 'false';

  const coarseParam = params.get('ruby_coarse');
  const fineAlignParam = params.get('ruby_fine_align');
  fineAlignCheckbox.checked =
    coarseParam !== '1' &&
    coarseParam !== 'true' &&
    fineAlignParam !== '0' &&
    fineAlignParam !== 'false';

  const hidePitchParam = params.get('ruby_hide_pitch_accents');
  showPitchCheckbox.checked =
    hidePitchParam !== '1' && hidePitchParam !== 'true';

  if (
    params.has('ruby_vowel_eq_choonpu') ||
    params.has('ruby_ha_eq_wa') ||
    params.has('ruby_he_eq_e') ||
    params.has('ruby_wo_eq_o')
  ) {
    onOpenEquivalences();
  }

  const internalsParam = params.get('internals');
  const showInternals = internalsParam === '1' || internalsParam === 'true';
  return {showInternals};
}

function syncUrlFromForm(
  form: HTMLFormElement,
  showSemioticsCheckbox: HTMLInputElement,
  fineAlignCheckbox: HTMLInputElement,
  showPitchCheckbox: HTMLInputElement,
  showInternals: boolean,
): void {
  const existingParams = new URLSearchParams(window.location.search);
  const nextParams = new URLSearchParams();

  // Preserve models_base_url override across form edits.
  const modelsBaseUrl = existingParams.get('models_base_url');
  if (modelsBaseUrl) {
    nextParams.set('models_base_url', modelsBaseUrl);
  }

  const formData = new FormData(form);
  const isStrictPronMode =
    (formData.get('ruby_prons') ?? 'strict') === 'strict';
  const inputElement = form.elements.namedItem('input');
  const defaultInput =
    inputElement instanceof HTMLTextAreaElement
      ? inputElement.defaultValue
      : null;
  for (const [name, value] of formData.entries()) {
    if (typeof value !== 'string') {
      continue;
    }
    // Keep the URL clean until the user edits the default sample text.
    if (name === 'input' && value === defaultInput) {
      continue;
    }
    if (name === 'model' && value === DEFAULT_MODEL_ID) {
      continue;
    }
    if (name === 'ruby_prons' && value === 'strict') {
      continue;
    }
    if (name === 'ruby_pauses' && value === 'none') {
      continue;
    }
    if (
      !isStrictPronMode &&
      (name === 'ruby_vowel_eq_choonpu' ||
        name === 'ruby_ha_eq_wa' ||
        name === 'ruby_he_eq_e' ||
        name === 'ruby_wo_eq_o')
    ) {
      continue;
    }
    nextParams.set(name, value);
  }

  if (!showSemioticsCheckbox.checked) {
    nextParams.set('ruby_hide_semiotics', '1');
  }

  if (!fineAlignCheckbox.checked) {
    nextParams.set('ruby_coarse', '1');
  }

  if (!showPitchCheckbox.checked) {
    nextParams.set('ruby_hide_pitch_accents', '1');
  }

  if (showInternals) {
    nextParams.set('internals', '1');
  }

  const query = nextParams.toString();
  const nextUrl = query
    ? `${window.location.pathname}?${query}${window.location.hash}`
    : `${window.location.pathname}${window.location.hash}`;
  history.replaceState(null, '', nextUrl);
}

function createWasmRubyAlignmentProvider(
  wasmModule: MecariWasmModule,
  engine: WasmMecariEngine,
  getAnalysisContext: () => {
    rawInput: string;
    normalizationEdits: WasmIcuEdits | null;
  },
): RubyAlignmentProvider {
  const engineClass = wasmModule.MecariWebDemoEngine;
  const modeEnum = wasmModule.PronCompareMode;
  return {
    get hasPronAligner(): boolean {
      return Boolean(engine.hasPronAligner());
    },
    alignPronunciation(
      surface: string,
      pronunciation: string,
      config: RubyRenderConfig,
      token?: RubyToken,
    ): readonly AlignedPronSpan[] {
      let modeVal = modeEnum.STRICT;
      if (config.pronCompareMode === 'fuzzy') {
        modeVal = modeEnum.FUZZY;
      } else if (config.pronCompareMode === 'custom') {
        modeVal = modeEnum.CUSTOM;
      }
      const wasmOptions: WasmPronCompareOptions = {
        mode: modeVal,
        vowelEqChoonpu: config.vowelEqChoonpu,
        haEqWa: config.haEqWa,
        heEqE: config.heEqE,
        woEqO: config.woEqO,
        fineGrained: config.fineGrained ?? true,
        mergeTrivialSpans: config.pronCompareMode === 'all',
        isSemiotic: Boolean(token?.isSemiotic),
      };
      const {rawInput, normalizationEdits} = getAnalysisContext();
      const statusOrSpans =
        normalizationEdits !== null &&
        token !== undefined &&
        token.normalizedSurface !== undefined &&
        token.origByteBegin !== undefined &&
        token.origByteEnd !== undefined &&
        token.normByteBegin !== undefined
          ? engine.alignTokenPronunciation(
              rawInput,
              normalizationEdits,
              token.origByteBegin,
              token.origByteEnd,
              token.normalizedSurface,
              token.normByteBegin,
              pronunciation,
              wasmOptions,
            )
          : engine.alignPronunciation(surface, pronunciation, wasmOptions);
      try {
        if (!statusOrSpans.ok) {
          return [];
        }
        const vec = statusOrSpans.value;
        try {
          const count = vec.size();
          const out: AlignedPronSpan[] = [];
          for (let i = 0; i < count; i++) {
            const item = vec.get(i);
            out.push({
              text: item.text,
              pronunciation: item.pronunciation,
              isTrivial: Boolean(item.isTrivial),
              isForeignScript: Boolean(item.isForeignScript),
            });
          }
          return out;
        } finally {
          vec.delete();
        }
      } finally {
        statusOrSpans.delete();
      }
    },
    splitIntoMorasForRuby(pron: string): readonly string[] {
      const vec = engineClass.splitIntoMorasForRuby(pron);
      try {
        const count = vec.size();
        const out: string[] = [];
        for (let i = 0; i < count; i++) {
          out.push(vec.get(i));
        }
        return out;
      } finally {
        vec.delete();
      }
    },
    countMoras(pron: string): number {
      return engineClass.countMoras(pron);
    },
    isSpecialPronunciation(pron: string): boolean {
      return Boolean(engineClass.isSpecialPronunciation(pron));
    },
    toKatakana(pron: string): string {
      return engineClass.toKatakana(pron);
    },
  };
}

function extractJsTokens(vecTokens: WasmVector<WasmToken>): RubyToken[] {
  const count = vecTokens.size();
  const tokens: RubyToken[] = [];
  for (let i = 0; i < count; i++) {
    const rawToken = vecTokens.get(i);
    try {
      const rawParts = rawToken.pronParts;
      try {
        const partsCount = rawParts.size();
        const pronParts: RubyPronPart[] = [];
        for (let j = 0; j < partsCount; j++) {
          const part = rawParts.get(j);
          pronParts.push({
            pronunciation: part.pronunciation,
            hasAccent: Boolean(part.hasAccent),
            phraseStart: Boolean(part.phraseStart),
            accentType: part.accentType,
            isForeignScript: Boolean(part.isForeignScript),
          });
        }
        tokens.push({
          leadingWhitespace: rawToken.leadingWhitespace,
          surface: rawToken.surface,
          normalizedSurface: rawToken.normalizedSurface,
          origByteBegin: rawToken.origByteBegin,
          origByteEnd: rawToken.origByteEnd,
          normByteBegin: rawToken.normByteBegin,
          normByteEnd: rawToken.normByteEnd,
          isSemiotic: Boolean(rawToken.isSemiotic),
          pronParts,
        });
      } finally {
        rawParts.delete();
      }
    } finally {
      rawToken.delete();
    }
  }
  return tokens;
}

async function copyRubyToClipboard(rubyEl: MecariRuby): Promise<void> {
  const plain = rubyEl.toPlainText();
  const html = rubyEl.toClipboardHtml();
  if (
    navigator.clipboard &&
    typeof navigator.clipboard.write === 'function' &&
    typeof ClipboardItem !== 'undefined'
  ) {
    const item = new ClipboardItem({
      'text/html': new Blob([html], {type: 'text/html'}),
      'text/plain': new Blob([plain], {type: 'text/plain'}),
    });
    await navigator.clipboard.write([item]);
    return;
  }
  if (
    navigator.clipboard &&
    typeof navigator.clipboard.writeText === 'function'
  ) {
    await navigator.clipboard.writeText(plain);
    return;
  }
  throw new Error('Clipboard API is unavailable in this browser context.');
}

document.addEventListener('DOMContentLoaded', async () => {
  registerServiceWorker();

  const form = document.getElementById('input-form') as HTMLFormElement;
  const inputTextArea = document.getElementById(
    'input-form-text',
  ) as HTMLTextAreaElement;
  const clearInputBtn = document.getElementById(
    'clear-input-btn',
  ) as HTMLButtonElement;
  const rubyToolbar = document.getElementById('ruby-toolbar') as HTMLElement;
  const pronModeSelect = document.getElementById(
    'ruby-prons-select',
  ) as HTMLSelectElement;
  const semioticsTooltipAnchor = document.getElementById(
    'ruby-semiotics-tooltip-anchor',
  ) as HTMLElement;
  const showSemioticsCheckbox = document.getElementById(
    'ruby-show-semiotics-checkbox',
  ) as HTMLInputElement;
  const fineAlignTooltipAnchor = document.getElementById(
    'ruby-fine-align-tooltip-anchor',
  ) as HTMLElement;
  const fineAlignCheckbox = document.getElementById(
    'ruby-fine-align-checkbox',
  ) as HTMLInputElement;
  const rubyPitchControl = document.getElementById(
    'ruby-pitch-control',
  ) as HTMLElement;
  const showPitchCheckbox = document.getElementById(
    'ruby-show-pitch-checkbox',
  ) as HTMLInputElement;
  const equivToggleBtn = document.getElementById(
    'ruby-equiv-toggle-btn',
  ) as HTMLButtonElement;
  const copyRubyBtn = document.getElementById(
    'copy-ruby-btn',
  ) as HTMLButtonElement;
  const customPronOptionsDiv = document.getElementById(
    'ruby-custom-pron-options',
  ) as HTMLElement;

  const progressBar = document.getElementById(
    'loading-progress-bar',
  ) as HTMLProgressElement;
  const loadingStatusDot = document.getElementById(
    'loading-status-dot',
  ) as HTMLElement;
  const loadingStatusText = document.getElementById(
    'loading-status-text',
  ) as HTMLElement;
  const activeModelBadge = document.getElementById(
    'active-model-badge',
  ) as HTMLElement;

  const errorBanner = document.getElementById('error-banner') as HTMLElement;
  const rubySection = document.getElementById('ruby-section') as HTMLElement;
  const rubyOutput = document.getElementById('ruby-output') as MecariRuby;
  const internalsBar = document.getElementById('internals-bar') as HTMLElement;
  const internalsToggleBtn = document.getElementById(
    'internals-toggle-btn',
  ) as HTMLButtonElement;
  const internalsSummaryEl = document.getElementById(
    'internals-summary',
  ) as HTMLElement;
  const internalsCtaLabel = document.getElementById(
    'internals-cta-label',
  ) as HTMLElement;
  const internalsPanel = document.getElementById(
    'internals-panel',
  ) as HTMLElement;
  const normalizationSection = document.getElementById(
    'normalization-section',
  ) as HTMLElement;
  const normalizationOutput = document.getElementById(
    'normalization-output',
  ) as HTMLElement;
  const latticeSection = document.getElementById(
    'lattice-section',
  ) as HTMLElement;
  const mecariLatticeEl = document.getElementById(
    'mecari-lattice',
  ) as HTMLElement;
  const accentLatticeSection = document.getElementById(
    'accent-lattice-section',
  ) as HTMLElement;
  const accentLatticeEl = document.getElementById(
    'accent-lattice',
  ) as HTMLElement;
  const modelHelpBtn = document.getElementById(
    'model-help-btn',
  ) as HTMLButtonElement;
  const modelHelpDialog = document.getElementById(
    'model-help-dialog',
  ) as HTMLDialogElement;
  const modelHelpCloseBtn = document.getElementById(
    'model-help-close-btn',
  ) as HTMLButtonElement;

  let equivalencesExpanded = false;
  let showInternals = false;
  let latestInternalsData: CachedInternalsData | null = null;
  let internalsDomDirty = false;

  const progress: ProgressPresenter = {
    show(message: string, fraction: number | null): void {
      loadingStatusDot.classList.add('is-loading');
      progressBar.classList.add('is-active');
      loadingStatusText.textContent = message;
      if (fraction === null) {
        progressBar.removeAttribute('value');
      } else {
        progressBar.max = 100;
        progressBar.value = Math.max(0, Math.min(100, fraction * 100));
      }
    },
    setReady(spec: ModelSpec): void {
      loadingStatusDot.classList.remove('is-loading');
      progressBar.classList.remove('is-active');
      loadingStatusText.textContent = spec.description;
      activeModelBadge.textContent = spec.filename;
    },
  };

  const showError = (message: string): void => {
    errorBanner.textContent = message;
    errorBanner.classList.remove('mecari-hidden');
  };

  const clearError = (): void => {
    errorBanner.textContent = '';
    errorBanner.classList.add('mecari-hidden');
  };

  const updateToolbarControlsState = (): void => {
    const isStrictMode = pronModeSelect.value === 'strict';
    equivToggleBtn.classList.toggle('mecari-invisible', !isStrictMode);
    equivToggleBtn.tabIndex = isStrictMode ? 0 : -1;
    if (isStrictMode) {
      equivToggleBtn.removeAttribute('aria-hidden');
    } else {
      equivToggleBtn.setAttribute('aria-hidden', 'true');
    }
    customPronOptionsDiv.classList.toggle(
      'mecari-hidden',
      !(isStrictMode && equivalencesExpanded),
    );
    equivToggleBtn.setAttribute(
      'aria-expanded',
      String(isStrictMode && equivalencesExpanded),
    );

    const formData = new FormData(form);
    const hasAnyEquiv =
      formData.get('ruby_vowel_eq_choonpu') === '1' ||
      formData.get('ruby_ha_eq_wa') === '1' ||
      formData.get('ruby_he_eq_e') === '1' ||
      formData.get('ruby_wo_eq_o') === '1';
    equivToggleBtn.classList.toggle('has-active-equiv', hasAnyEquiv);

    const hasInput = inputTextArea.value.length > 0;
    clearInputBtn.classList.toggle('mecari-invisible', !hasInput);
    clearInputBtn.tabIndex = hasInput ? 0 : -1;
    if (hasInput) {
      clearInputBtn.removeAttribute('aria-hidden');
    } else {
      clearInputBtn.setAttribute('aria-hidden', 'true');
    }
  };

  const setPitchControlVisibility = (visible: boolean): void => {
    rubyPitchControl.classList.toggle('mecari-invisible', !visible);
    showPitchCheckbox.tabIndex = visible ? 0 : -1;
    if (visible) {
      rubyPitchControl.removeAttribute('aria-hidden');
    } else {
      if (document.activeElement === showPitchCheckbox) {
        showPitchCheckbox.blur();
      }
      rubyPitchControl.setAttribute('aria-hidden', 'true');
    }
  };

  const formatInternalsSummary = (data: CachedInternalsData): string => {
    const parts: string[] = [];
    if (data.hasNormalizationChanges && data.changeCount > 0) {
      parts.push(
        data.changeCount === 1
          ? '1 normalization edit'
          : `${data.changeCount} normalization edits`,
      );
    } else {
      parts.push('Input already normalized');
    }
    if (data.hasPitchAccent && data.accentLatticeJson.length > 0) {
      parts.push('Mecari & pitch-accent lattices');
    } else if (data.latticeJson.length > 0) {
      parts.push('Mecari lattice');
    }
    return parts.join(' · ');
  };

  const applyInternalsVisibility = (): void => {
    internalsToggleBtn.setAttribute('aria-expanded', String(showInternals));
    internalsCtaLabel.textContent = showInternals
      ? 'Hide internals'
      : 'Show internals';

    if (latestInternalsData === null) {
      internalsBar.classList.add('mecari-hidden');
      internalsPanel.classList.add('mecari-hidden');
      return;
    }

    internalsSummaryEl.textContent =
      formatInternalsSummary(latestInternalsData);
    internalsBar.classList.remove('mecari-hidden');

    if (!showInternals) {
      internalsPanel.classList.add('mecari-hidden');
      if (internalsDomDirty) {
        // Keep hidden custom elements free of stale SVG layout while collapsed.
        normalizationOutput.replaceChildren();
        normalizationSection.classList.add('mecari-hidden');
        mecariLatticeEl.removeAttribute('data-lattice');
        latticeSection.classList.add('mecari-hidden');
        accentLatticeEl.removeAttribute('data-lattice');
        accentLatticeSection.classList.add('mecari-hidden');
      }
      return;
    }

    internalsPanel.classList.remove('mecari-hidden');
    if (!internalsDomDirty) {
      return;
    }

    const data = latestInternalsData;
    if (data.hasNormalizationChanges && data.editSpans.length > 0) {
      const inputUtf8 = textEncoder.encode(data.rawInput);
      const outputUtf8 = textEncoder.encode(data.normalizedText);
      renderNormalizationAlignmentFromSpans(
        inputUtf8,
        data.editSpans,
        outputUtf8,
        normalizationOutput,
      );
      normalizationSection.classList.remove('mecari-hidden');
    } else {
      normalizationOutput.replaceChildren();
      normalizationSection.classList.add('mecari-hidden');
    }

    if (data.latticeJson.length > 0) {
      mecariLatticeEl.setAttribute('data-lattice', data.latticeJson);
      latticeSection.classList.remove('mecari-hidden');
    } else {
      mecariLatticeEl.removeAttribute('data-lattice');
      latticeSection.classList.add('mecari-hidden');
    }

    if (data.hasPitchAccent && data.accentLatticeJson.length > 0) {
      accentLatticeEl.setAttribute('data-lattice', data.accentLatticeJson);
      accentLatticeSection.classList.remove('mecari-hidden');
    } else {
      accentLatticeEl.removeAttribute('data-lattice');
      accentLatticeSection.classList.add('mecari-hidden');
    }

    internalsDomDirty = false;
  };

  const hasExplicitModelUrlParam = new URLSearchParams(
    window.location.search,
  ).has('model');
  const initialUrlState = populateFormFromUrl(
    form,
    showSemioticsCheckbox,
    fineAlignCheckbox,
    showPitchCheckbox,
    () => {
      equivalencesExpanded = true;
    },
  );
  showInternals = initialUrlState.showInternals;
  setSelectedModelId(form, getSelectedModelId(form));
  updateToolbarControlsState();
  inputTextArea.focus({preventScroll: true});
  const initialCursorPos = inputTextArea.value.length;
  inputTextArea.setSelectionRange(initialCursorPos, initialCursorPos);

  setupTooltipAnchor(semioticsTooltipAnchor);
  setupTooltipAnchor(fineAlignTooltipAnchor);

  modelHelpBtn.addEventListener('click', () => {
    if (!modelHelpDialog.open) {
      modelHelpDialog.showModal();
    }
  });
  modelHelpCloseBtn.addEventListener('click', () => {
    modelHelpDialog.close();
  });
  modelHelpDialog.addEventListener('click', (event: MouseEvent) => {
    if (event.target !== modelHelpDialog) {
      return;
    }
    if (event.clientX === 0 && event.clientY === 0) {
      return;
    }
    const rect = modelHelpDialog.getBoundingClientRect();
    const isOutside =
      event.clientX < rect.left ||
      event.clientX > rect.right ||
      event.clientY < rect.top ||
      event.clientY > rect.bottom;
    if (isOutside) {
      modelHelpDialog.close();
    }
  });

  let wasmModule: MecariWasmModule | null = null;
  let engine: WasmMecariEngine | null = null;
  let alignmentProvider: RubyAlignmentProvider | null = null;
  let activeAnalysisRawInput = '';
  let activeNormalizationEdits: WasmIcuEdits | null = null;
  let pronAlignerLoadPromise: Promise<void> | null = null;
  const modelLoadPromises = new Map<string, Promise<void>>();
  let requestSequence = 0;

  const createModelProgress = (targetModelId: string): ProgressPresenter => ({
    show(message: string, fraction: number | null): void {
      if (getSelectedModelId(form) === targetModelId) {
        progress.show(message, fraction);
      }
    },
    setReady(targetSpec: ModelSpec): void {
      if (getSelectedModelId(form) === targetModelId) {
        progress.setReady(targetSpec);
      }
    },
  });

  const ensurePronAlignerLoaded = (
    wasm: MecariWasmModule,
    eng: WasmMecariEngine,
  ): Promise<void> => {
    if (eng.hasPronAligner()) {
      return Promise.resolve();
    }
    if (pronAlignerLoadPromise !== null) {
      return pronAlignerLoadPromise;
    }
    const alignerProgress: ProgressPresenter = {
      show(message: string, fraction: number | null): void {
        if (!eng.hasPronAligner()) {
          progress.show(message, fraction);
        }
      },
      setReady(targetSpec: ModelSpec): void {
        progress.setReady(targetSpec);
      },
    };
    pronAlignerLoadPromise = (async () => {
      try {
        const {response: resp, cacheDone} = await openAssetResponse(
          PRON_ALIGNER_FILENAME,
        );
        const chunks: Uint8Array[] = [];
        let total = 0;
        await readResponseWithProgress(
          resp,
          PRON_ALIGNER_FILENAME,
          alignerProgress,
          (chunk) => {
            chunks.push(chunk);
            total += chunk.byteLength;
          },
        );
        await cacheDone;
        const combined = new Uint8Array(total);
        let offset = 0;
        for (const chunk of chunks) {
          combined.set(chunk, offset);
          offset += chunk.byteLength;
        }
        withWasmBytes(wasm, combined, (ptr, len) => {
          checkWasmStatus(
            eng.loadPronAlignerBytesPtr(ptr, len),
            `Loading ${PRON_ALIGNER_FILENAME}`,
          );
        });
      } catch (err: unknown) {
        pronAlignerLoadPromise = null;
        throw err;
      }
    })();
    return pronAlignerLoadPromise;
  };

  const ensureModelLoaded = (
    wasm: MecariWasmModule,
    eng: WasmMecariEngine,
    spec: ModelSpec,
  ): Promise<void> => {
    if (eng.hasModel(spec.id)) {
      return Promise.resolve();
    }
    const inFlight = modelLoadPromises.get(spec.id);
    if (inFlight !== undefined) {
      return inFlight;
    }
    const scopedProgress = createModelProgress(spec.id);
    const loadPromise = (async () => {
      let decompressor: WasmStreamingXzDecompressor | null = null;
      try {
        const {response: resp, cacheDone} = await openAssetResponse(
          spec.filename,
        );
        decompressor = new wasm.StreamingXzDecompressor();
        const activeDecompressor = decompressor;
        await readResponseWithProgress(
          resp,
          spec.filename,
          scopedProgress,
          (chunk) => {
            withWasmBytes(wasm, chunk, (ptr, len) => {
              checkWasmStatus(
                activeDecompressor.feedChunkPtr(ptr, len),
                `Decompressing ${spec.filename}`,
              );
            });
          },
        );
        await cacheDone;
        scopedProgress.show(`Initializing ${spec.label}…`, 1);
        await new Promise<void>((resolve) => {
          requestAnimationFrame(() => resolve());
        });
        checkWasmStatus(
          eng.loadModelFromDecompressor(spec.id, activeDecompressor),
          `Initializing ${spec.filename}`,
        );
      } catch (err: unknown) {
        modelLoadPromises.delete(spec.id);
        throw err;
      } finally {
        if (decompressor !== null) {
          decompressor.delete();
        }
      }
    })();
    modelLoadPromises.set(spec.id, loadPromise);
    return loadPromise;
  };

  const clearOutputs = (): void => {
    latestInternalsData = null;
    internalsDomDirty = false;
    rubyOutput.clear();
    rubySection.classList.add('mecari-hidden');
    internalsBar.classList.add('mecari-hidden');
    internalsPanel.classList.add('mecari-hidden');
    normalizationOutput.replaceChildren();
    normalizationSection.classList.add('mecari-hidden');
    mecariLatticeEl.removeAttribute('data-lattice');
    latticeSection.classList.add('mecari-hidden');
    accentLatticeEl.removeAttribute('data-lattice');
    accentLatticeSection.classList.add('mecari-hidden');
  };

  const probeAvailableModels = async (): Promise<Set<string>> => {
    const available = new Set<string>();
    const cache = await openModelCache();
    await Promise.all(
      MODELS.map(async (candidate) => {
        const url = resolveModelAssetUrl(candidate.filename);
        try {
          const resp = await fetch(url, {
            method: 'HEAD',
          });
          if (resp.ok) {
            available.add(candidate.id);
            return;
          }
        } catch {
          // Fall back to CacheStorage below when unreachable or offline.
        }
        if (cache !== null) {
          try {
            const cached = await cache.match(url);
            if (cached) {
              available.add(candidate.id);
            }
          } catch {
            // Ignore CacheStorage lookup errors while probing models.
          }
        }
      }),
    );
    return available;
  };

  const applyAvailableModelPills = (availableModelIds: Set<string>): void => {
    if (availableModelIds.size === 0) {
      return;
    }
    const currentModelId = getSelectedModelId(form);
    const radios = form.querySelectorAll<HTMLInputElement>(
      'input[type="radio"][name="model"]',
    );
    for (const radio of Array.from(radios)) {
      const isAvailable =
        availableModelIds.has(radio.value) || radio.value === currentModelId;
      radio.disabled = !isAvailable;
      const pillLabel = radio.closest('label');
      if (pillLabel) {
        pillLabel.title = isAvailable
          ? ''
          : navigator.onLine === false
            ? 'Not cached for offline use'
            : 'Unavailable in local ./models/ directory';
      }
    }
  };

  const runAnalysis = async (): Promise<void> => {
    if (wasmModule === null || engine === null || alignmentProvider === null) {
      return;
    }
    const seq = ++requestSequence;
    clearError();
    updateToolbarControlsState();
    syncUrlFromForm(
      form,
      showSemioticsCheckbox,
      fineAlignCheckbox,
      showPitchCheckbox,
      showInternals,
    );

    const selectedModelId = getSelectedModelId(form);
    const selectedModel =
      MODELS.find((m) => m.id === selectedModelId) ?? MODELS[0];
    activeModelBadge.textContent = selectedModel.filename;
    const rawInput = inputTextArea.value;

    try {
      await ensurePronAlignerLoaded(wasmModule, engine);
      await ensureModelLoaded(wasmModule, engine, selectedModel);
      if (seq !== requestSequence) {
        return;
      }
      progress.setReady(selectedModel);

      if (rawInput.trim().length === 0) {
        clearOutputs();
        return;
      }

      const statusOrRes = engine.analyze(selectedModel.id, rawInput);
      try {
        if (!statusOrRes.ok) {
          const status = statusOrRes.status;
          try {
            showError(`Analysis failed: ${status.message}`);
          } finally {
            status.delete();
          }
          clearOutputs();
          return;
        }

        const analysisResult = statusOrRes.value;
        try {
          const normalizedText = analysisResult.normalizedText;
          const hasNormalizationChanges = Boolean(
            analysisResult.hasNormalizationChanges,
          );
          const hasPitchAccent = Boolean(analysisResult.hasPitchAccent);
          const trailingWhitespace = analysisResult.trailingWhitespace;
          const latticeJson = analysisResult.latticeJson;
          const accentLatticeJson = analysisResult.accentLatticeJson;

          setPitchControlVisibility(hasPitchAccent);

          const vecTokens = analysisResult.tokens;
          let tokens: RubyToken[] = [];
          try {
            tokens = extractJsTokens(vecTokens);
          } finally {
            vecTokens.delete();
          }

          if (tokens.length === 0) {
            clearOutputs();
            return;
          }

          const edits = hasNormalizationChanges
            ? analysisResult.normalizationEdits
            : null;
          let editSpans: NormalizationEditSpan[] = [];
          let changeCount = 0;
          activeAnalysisRawInput = rawInput;
          activeNormalizationEdits = edits;
          try {
            // Section 1: Annotated <mecari-ruby> output displaying rawInput.
            const rubyConfig = readRubyRenderConfig(
              form,
              showSemioticsCheckbox.checked,
              fineAlignCheckbox.checked,
              showPitchCheckbox.checked,
              hasPitchAccent,
            );
            rubyOutput.render(
              tokens,
              rubyConfig,
              alignmentProvider,
              trailingWhitespace,
            );
            rubySection.classList.remove('mecari-hidden');

            if (hasNormalizationChanges && edits !== null) {
              const extracted = extractNormalizationEditSpans(edits, showError);
              editSpans = extracted.spans;
              changeCount = extracted.changeCount;
            }
          } finally {
            activeNormalizationEdits = null;
            if (edits !== null) {
              edits.delete();
            }
          }

          // Cache internals & render lazily only when internals are expanded.
          latestInternalsData = {
            rawInput,
            normalizedText,
            hasNormalizationChanges,
            editSpans,
            changeCount,
            hasPitchAccent,
            latticeJson,
            accentLatticeJson,
          };
          internalsDomDirty = true;
          applyInternalsVisibility();
        } finally {
          analysisResult.delete();
        }
      } finally {
        statusOrRes.delete();
      }
    } catch (err: unknown) {
      if (seq === requestSequence) {
        progress.setReady(selectedModel);
        showError(err instanceof Error ? err.message : String(err));
      }
    }
  };

  try {
    progress.show('Loading Mecari WebAssembly runtime…', null);
    const [loadedWasm, availableModelIds] = await Promise.all([
      loadMecariWasm(),
      probeAvailableModels(),
    ]);
    wasmModule = loadedWasm;
    engine = new wasmModule.MecariWebDemoEngine();
    alignmentProvider = createWasmRubyAlignmentProvider(
      wasmModule,
      engine,
      () => ({
        rawInput: activeAnalysisRawInput,
        normalizationEdits: activeNormalizationEdits,
      }),
    );

    if (availableModelIds.size > 0) {
      const currentModelId = getSelectedModelId(form);
      if (!hasExplicitModelUrlParam && !availableModelIds.has(currentModelId)) {
        const firstAvailable = MODELS.find((m) => availableModelIds.has(m.id));
        if (firstAvailable !== undefined) {
          setSelectedModelId(form, firstAvailable.id);
        }
      }
      applyAvailableModelPills(availableModelIds);
    }

    const refreshAvailableModelPills = (): void => {
      void probeAvailableModels().then((ids) => {
        applyAvailableModelPills(ids);
      });
    };
    window.addEventListener('online', refreshAvailableModelPills);
    window.addEventListener('offline', refreshAvailableModelPills);

    clearInputBtn.addEventListener('click', () => {
      inputTextArea.value = '';
      updateToolbarControlsState();
      syncUrlFromForm(
        form,
        showSemioticsCheckbox,
        fineAlignCheckbox,
        showPitchCheckbox,
        showInternals,
      );
      clearOutputs();
      inputTextArea.focus();
    });

    let copyFeedbackTimer: number | null = null;
    copyRubyBtn.addEventListener('click', () => {
      void (async () => {
        try {
          await copyRubyToClipboard(rubyOutput);
          if (copyFeedbackTimer !== null) {
            window.clearTimeout(copyFeedbackTimer);
          }
          copyRubyBtn.textContent = 'Copied!';
          copyRubyBtn.classList.add('is-copied');
          copyFeedbackTimer = window.setTimeout(() => {
            copyRubyBtn.textContent = 'Copy';
            copyRubyBtn.classList.remove('is-copied');
            copyFeedbackTimer = null;
          }, 1500);
        } catch (err: unknown) {
          showError(
            `Failed to copy output: ${
              err instanceof Error ? err.message : String(err)
            }`,
          );
        }
      })();
    });

    equivToggleBtn.addEventListener('click', () => {
      equivalencesExpanded = !equivalencesExpanded;
      updateToolbarControlsState();
    });

    internalsToggleBtn.addEventListener('click', () => {
      showInternals = !showInternals;
      applyInternalsVisibility();
      syncUrlFromForm(
        form,
        showSemioticsCheckbox,
        fineAlignCheckbox,
        showPitchCheckbox,
        showInternals,
      );
    });

    inputTextArea.addEventListener('input', () => {
      void runAnalysis();
    });
    form.addEventListener('change', () => {
      void runAnalysis();
    });
    rubyToolbar.addEventListener('change', () => {
      void runAnalysis();
    });
    form.addEventListener('submit', (event) => {
      event.preventDefault();
      void runAnalysis();
    });
    window.addEventListener('popstate', () => {
      equivalencesExpanded = false;
      const poppedState = populateFormFromUrl(
        form,
        showSemioticsCheckbox,
        fineAlignCheckbox,
        showPitchCheckbox,
        () => {
          equivalencesExpanded = true;
        },
      );
      showInternals = poppedState.showInternals;
      setSelectedModelId(form, getSelectedModelId(form));
      updateToolbarControlsState();
      void runAnalysis();
    });

    await runAnalysis();
  } catch (err: unknown) {
    loadingStatusDot.classList.remove('is-loading');
    progressBar.classList.remove('is-active');
    showError(
      `Failed to initialize Mecari WebAssembly demo: ${
        err instanceof Error ? err.message : String(err)
      }`,
    );
  }
});
