#pragma once

#include <Epub/Page.h>

#include <memory>
#include <string>
#include <vector>

#include "fontIds.h"

class GfxRenderer;

// Book descriptions, clippings and plugin texts are UI text: the Allo UI body
// face. A dictionary definition is set like the book instead.
constexpr int DICT_TEXT_FONT_ID = UI_10_FONT_ID;

// Lays out a StarDict HTML definition through the EPUB chapter parser,
// yielding the same styled, paginated Pages the reader renders. Returns false
// when the fragment cannot be normalized into parseable XHTML (or on OOM) —
// the caller falls back to the plain-text viewer path.
bool buildDictionaryHtmlPages(GfxRenderer& renderer, const std::string& definition, uint16_t viewportWidth,
                              uint16_t viewportHeight, std::vector<std::unique_ptr<Page>>& pagesOut,
                              int fontId = DICT_TEXT_FONT_ID, float lineCompression = 1.0f);
