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

import {
  RubyAlignmentProvider,
  RubyRenderConfig,
  RubyToken,
  renderTokensToRubyDom,
  rubyDomToClipboardHtml,
  rubyDomToPlainText,
} from './ruby_renderer';

/**
 * `<mecari-ruby>` custom element displaying annotated Japanese `<ruby>` tokens.
 *
 * Renders into Light DOM so native multi-token text selection, copy/paste with
 * `<rp>(</rp><rt>...</rt><rp>)</rp>`, and browser find-in-page work naturally
 * across token boundaries.
 */
export class MecariRuby extends HTMLElement {
  /** Clears all rendered ruby tokens from this element. */
  clear(): void {
    this.replaceChildren();
  }

  /** Renders `tokens` and optional `trailingWhitespace` into Light DOM. */
  render(
    tokens: readonly RubyToken[],
    config: RubyRenderConfig,
    provider: RubyAlignmentProvider,
    trailingWhitespace = '',
  ): void {
    renderTokensToRubyDom(tokens, config, provider, this, trailingWhitespace);
  }

  /**
   * Returns portable `<span lang="ja">...</span>` HTML for rich `text/html`
   * clipboard copy without internal demo classes.
   */
  toClipboardHtml(): string {
    return rubyDomToClipboardHtml(this);
  }

  /**
   * Returns plain text with `<rp>(</rp><rt>...</rt><rp>)</rp>` annotations and
   * `"\n"` line breaks preserved from `<br>` elements.
   */
  toPlainText(): string {
    return rubyDomToPlainText(this);
  }
}

if (!customElements.get('mecari-ruby')) {
  customElements.define('mecari-ruby', MecariRuby);
}

declare global {
  interface HTMLElementTagNameMap {
    'mecari-ruby': MecariRuby;
  }
}
