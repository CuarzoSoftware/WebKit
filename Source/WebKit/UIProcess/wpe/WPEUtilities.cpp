/*
 * Copyright (C) 2025 Igalia S.L.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE COMPUTER, INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE COMPUTER, INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "WPEUtilities.h"

#if ENABLE(WPE_PLATFORM)
#include <WebCore/PasteboardCustomData.h>
#include <WebCore/SharedBuffer.h>
#include <wpe/wpe-platform.h>
#include <wtf/glib/GSpanExtras.h>
#include <wtf/text/StringBuilder.h>
#endif

namespace WKWPE {

bool isUsingWPEPlatformAPI()
{
#if ENABLE(WPE_PLATFORM)
    return !!g_type_class_peek(WPE_TYPE_DISPLAY);
#else
    return false;
#endif
}

#if ENABLE(WPE_PLATFORM)
static void setContentBytes(WPEClipboardContent* content, const char* format, std::span<const char> data)
{
    GRefPtr<GBytes> bytes = adoptGRef(g_bytes_new(data.data(), data.size()));
    wpe_clipboard_content_set_bytes(content, format, bytes.get());
}

static String contentString(WPEClipboardContent* content, const char* format)
{
    auto* bytes = wpe_clipboard_content_get_bytes(content, format);
    return bytes ? String::fromUTF8(span(bytes)) : String();
}

GRefPtr<WPEClipboardContent> clipboardContentFromSelectionData(const WebCore::SelectionData& selectionData)
{
    GRefPtr<WPEClipboardContent> content = adoptGRef(wpe_clipboard_content_new());
    if (selectionData.hasText())
        wpe_clipboard_content_set_text(content.get(), selectionData.text().utf8().data());
    if (selectionData.hasMarkup())
        setContentBytes(content.get(), "text/html", selectionData.markup().utf8().span());
    if (selectionData.hasURIList()) {
        StringBuilder uriList;
        for (auto& line : selectionData.uriList().split('\n')) {
            auto uri = line.trim(deprecatedIsSpaceOrNewline);
            if (!uri.isEmpty() && !URL { uri }.protocolIsFile())
                uriList.append(uri, "\r\n"_s);
        }
        if (!uriList.isEmpty())
            setContentBytes(content.get(), "text/uri-list", uriList.toString().utf8().span());
    }
    if (auto& customData = selectionData.customData()) {
        auto bytes = customData->createGBytes();
        wpe_clipboard_content_set_bytes(content.get(), WebCore::PasteboardCustomData::wpeType().characters(), bytes.get());
    }
    return content;
}

WebCore::SelectionData selectionDataFromClipboardContent(WPEClipboardContent* content)
{
    WebCore::SelectionData selectionData;
    if (const char* text = wpe_clipboard_content_get_text(content))
        selectionData.setText(String::fromUTF8(text));
    if (auto markup = contentString(content, "text/html"); !markup.isEmpty())
        selectionData.setMarkup(markup);
    if (auto uriList = contentString(content, "text/uri-list"); !uriList.isEmpty())
        selectionData.setURIList(uriList);
    if (auto* bytes = wpe_clipboard_content_get_bytes(content, WebCore::PasteboardCustomData::wpeType().characters()))
        selectionData.setCustomData(WebCore::SharedBuffer::create(bytes));
    return selectionData;
}
#endif

} // namespace WKWPE
