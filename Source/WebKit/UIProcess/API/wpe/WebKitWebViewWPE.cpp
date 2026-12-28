/*
 * Copyright (C) 2017 Igalia S.L.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"
#include "WebKitWebView.h"

#include "PageClientImpl.h"
#include "WPEWebView.h"
#include "WPEUtilities.h"
#include "WebInspectorUIProxy.h"
#include "WebKitColorPrivate.h"
#include "WebKitEnumTypes.h"
#include "WebKitImagePrivate.h"
#include "WebKitScriptDialogPrivate.h"
#include "WebKitWebViewPrivate.h"

#include <WebCore/DragActions.h>
#include <WebCore/SelectionData.h>
#include <cmath>
#include <WebCore/ShareableBitmap.h>
#include <wtf/glib/GRefPtr.h>

#if ENABLE(WPE_PLATFORM)
#include <wpe/GRefPtrWPE.h>
#include <wpe/wpe-platform.h>
#endif

gboolean webkitWebViewAuthenticate(WebKitWebView*, WebKitAuthenticationRequest*)
{
    return FALSE;
}

gboolean webkitWebViewScriptDialog(WebKitWebView* webview, WebKitScriptDialog* dialog)
{
    if (webkit_web_view_is_controlled_by_automation(webview)) {
        webkit_script_dialog_ref(dialog);
        dialog->isUserHandled = false;
    }

    return FALSE;
}

gboolean webkitWebViewRunFileChooser(WebKitWebView*, WebKitFileChooserRequest*)
{
    return FALSE;
}

void webkitWebViewMaximizeWindow(WebKitWebView*, CompletionHandler<void()>&& completionHandler)
{
    completionHandler();
}

void webkitWebViewMinimizeWindow(WebKitWebView*, CompletionHandler<void()>&& completionHandler)
{
    completionHandler();
}

void webkitWebViewRestoreWindow(WebKitWebView*, CompletionHandler<void()>&& completionHandler)
{
    completionHandler();
}

#if USE(LIBWPE)
/**
 * webkit_web_view_new:
 * @backend: (transfer full) (nullable): wrapped WPE view backend which
 *    will determine the behavior of the new [class@WebView], or %NULL to use the WPE platform API.
 *
 * Creates a new web view with a default configuration.
 *
 * The new view will use the default [class@WebContext] and will not
 * have an associated [class@UserContentManager].
 *
 * Set the [property@WebView:web-context],
 * [property@WebView:user-content-manager] or [property@WebView:settings]
 * properties at construction to use a different configuration.
 *
 * Returns: The newly created web view.
 */
WebKitWebView* webkit_web_view_new(WebKitWebViewBackend* backend)
{
#if ENABLE(WPE_PLATFORM)
    g_return_val_if_fail(!backend || !WKWPE::isUsingWPEPlatformAPI(), nullptr);
#else
    g_return_val_if_fail(backend, nullptr);
#endif

    return WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW,
        "backend", backend,
        "web-context", webkit_web_context_get_default(),
        nullptr));
}

#if !ENABLE(2022_GLIB_API)
/**
 * webkit_web_view_new_with_context:
 * @backend: (transfer full) (not nullable): wrapped WPE view backend which
 *    will determine the behavior of the new [class@WebView].
 * @context: the web context the new [class@WebView] will use.
 *
 * Creates a new web view with a given context.
 *
 * The new web view will use the given [class@WebContext] and will not have
 * an associated [class@UserContentManager].
 *
 * See also [ctor@WebView.new_with_user_content_manager] and
 * [ctor@WebView.new_with_settings].
 *
 * Returns: The newly created web view.
 */
WebKitWebView* webkit_web_view_new_with_context(WebKitWebViewBackend* backend, WebKitWebContext* context)
{
    g_return_val_if_fail(backend, nullptr);
    g_return_val_if_fail(WEBKIT_IS_WEB_CONTEXT(context), nullptr);

    return WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW,
        "backend", backend,
#if !ENABLE(2022_GLIB_API)
        "is-ephemeral", webkit_web_context_is_ephemeral(context),
#endif
        "web-context", context,
        nullptr));
}
#endif

#if !ENABLE(2022_GLIB_API)
/**
 * webkit_web_view_new_with_related_view: (constructor)
 * @backend: (transfer full) (not nullable): wrapped WPE view backend which
 *    will determine the behavior of the new [class@WebView].
 * @web_view: the related web view.
 *
 * Creates a new web view sharing the same configuration and web process as another.
 *
 * A related view should always be set when creating a [class@WebView] in a handler
 * for the [signal@WebView::create] signal.
 *
 * The new view will also have the same [class@UserContentManager] and
 * [class@Settings] as the related @web_view.
 *
 * Returns: (transfer full): The newly created web view.
 *
 * Since: 2.4
 */
WebKitWebView* webkit_web_view_new_with_related_view(WebKitWebViewBackend* backend, WebKitWebView* webView)
{
    g_return_val_if_fail(backend, nullptr);
    g_return_val_if_fail(WEBKIT_IS_WEB_VIEW(webView), nullptr);

    return WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW,
        "backend", backend,
        "user-content-manager", webkit_web_view_get_user_content_manager(webView),
        "settings", webkit_web_view_get_settings(webView),
        "related-view", webView,
        nullptr));
}

/**
 * webkit_web_view_new_with_settings:
 * @backend: (transfer full) (not nullable): wrapped WPE view backend which
 *    will determine the behavior of the new [class@WebView].
 * @settings: settings for the new view.
 *
 * Creates a new web view with the given settings.
 *
 * See also [ctor@WebView.new_with_context] and
 * [ctor@WebView.new_with_user_content_manager].
 *
 * Returns: (transfer full): The newly created web view.
 *
 * Since: 2.6
 */
WebKitWebView* webkit_web_view_new_with_settings(WebKitWebViewBackend* backend, WebKitSettings* settings)
{
    g_return_val_if_fail(backend, nullptr);
    g_return_val_if_fail(WEBKIT_IS_SETTINGS(settings), nullptr);

    return WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW,
        "backend", backend,
        "settings", settings,
        nullptr));
}

/**
 * webkit_web_view_new_with_user_content_manager:
 * @backend: (transfer full) (not nullable): wrapped WPE view backend which
 *    will determine the behavior of the new [class@WebView].
 * @user_content_manager: the user content manager for the new view.
 *
 * Creates a new web view with the given user content manager.
 *
 * The content loaded in the new [class@WebView] may be affected by the
 * configuration of the given [class@UserContentManager].
 *
 * Returns: (transfer full): The newly created web view.
 *
 * Since: 2.6
 */
WebKitWebView* webkit_web_view_new_with_user_content_manager(WebKitWebViewBackend* backend, WebKitUserContentManager* userContentManager)
{
    g_return_val_if_fail(backend, nullptr);
    g_return_val_if_fail(WEBKIT_IS_USER_CONTENT_MANAGER(userContentManager), nullptr);

    return WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW,
        "backend", backend,
        "user-content-manager", userContentManager,
        nullptr));
}
#endif
#endif // USE(LIBWPE)

/**
 * webkit_web_view_set_background_color:
 * @web_view: a #WebKitWebView
 * @color: a #WebKitColor
 *
 * Sets the color that will be used to draw the @web_view background before
 * the actual contents are rendered. Note that if the web page loaded in @web_view
 * specifies a background color, it will take precedence over the @color.
 * By default the @web_view background color is opaque white.
 *
 * Since: 2.24
 */
void webkit_web_view_set_background_color(WebKitWebView* webView, WebKitColor* backgroundColor)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));
    g_return_if_fail(backgroundColor);

    auto& page = webkitWebViewGetPage(webView);
    auto color = webkitColorToWebCoreColor(backgroundColor);
    page.setBackgroundColor(color);
#if ENABLE(WPE_PLATFORM)
    if (auto* view = static_cast<WebKit::PageClientImpl&>(*page.pageClient()).wpeView()) {
        if (color.isOpaque()) {
            WPERectangle rect { 0, 0, wpe_view_get_width(view), wpe_view_get_height(view) };
            wpe_view_set_opaque_rectangles(view, &rect, 1);
        } else
            wpe_view_set_opaque_rectangles(view, nullptr, 0);
    }
#endif
}

/**
 * webkit_web_view_get_background_color:
 * @web_view: a #WebKitWebView
 * @color: (out): a #WebKitColor to fill in with the background color
 *
 * Gets the color that is used to draw the @web_view background before the
 * actual contents are rendered. For more information see also
 * webkit_web_view_set_background_color().
 *
 * Since: 2.24
 */
void webkit_web_view_get_background_color(WebKitWebView* webView, WebKitColor* color)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));
    auto& page = webkitWebViewGetPage(webView);

    auto& webCoreColor = page.backgroundColor();
    webkitColorFillFromWebCoreColor(webCoreColor.value_or(WebCore::Color::white), color);
}

guint createShowOptionMenuSignal(WebKitWebViewClass* webViewClass)
{
    /**
     * WebKitWebView::show-option-menu:
     * @web_view: the #WebKitWebView on which the signal is emitted
     * @menu: the #WebKitOptionMenu
     * @rectangle: the option element area
     *
     * This signal is emitted when a select element in @web_view needs to display a
     * dropdown menu. This signal can be used to show a custom menu, using @menu to get
     * the details of all items that should be displayed. The area of the element in the
     * #WebKitWebView is given as @rectangle parameter, it can be used to position the
     * menu.
     * To handle this signal asynchronously you should keep a ref of the @menu.
     *
     * Returns: %TRUE to stop other handlers from being invoked for the event.
     *   %FALSE to propagate the event further.
     *
     * Since: 2.28
     */
    return g_signal_new(
        "show-option-menu",
        G_TYPE_FROM_CLASS(webViewClass),
        G_SIGNAL_RUN_LAST,
        G_STRUCT_OFFSET(WebKitWebViewClass, show_option_menu),
        g_signal_accumulator_true_handled, nullptr,
        g_cclosure_marshal_generic,
        G_TYPE_BOOLEAN, 2,
        WEBKIT_TYPE_OPTION_MENU,
        WEBKIT_TYPE_RECTANGLE | G_SIGNAL_TYPE_STATIC_SCOPE);
}

#if ENABLE(WPE_PLATFORM)
/**
 * webkit_web_view_toggle_inspector:
 * @web_view: a #WebKitWebView
 *
 * Show or hide the web inspector of @web_view.
 * Note that local inspector is only supported by
 * WPEWebKit when using WPE Platform API.
 *
 * Since: 2.46
 */
void webkit_web_view_toggle_inspector(WebKitWebView* webView)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));

    auto& page = webkitWebViewGetPage(webView);
    if (!page.wpeView()) {
        g_warning("Local inspector is only supported by WPEWebKit when using WPE Platform API");
        return;
    }

    auto* inspector = page.inspector();
    if (!inspector)
        return;

    if (inspector->isVisible())
        inspector->close();
    else
        inspector->show();
}

#if ENABLE(DRAG_SUPPORT)
enum {
    START_DRAG,
    DRAG_OPERATION_CHANGED,

    LAST_DRAG_SIGNAL
};

static std::array<unsigned, LAST_DRAG_SIGNAL> dragSignals;

static WebKitDragOperation toWebKitDragOperation(OptionSet<WebCore::DragOperation> operations)
{
    unsigned result = WEBKIT_DRAG_OPERATION_NONE;
    if (operations.contains(WebCore::DragOperation::Copy))
        result |= WEBKIT_DRAG_OPERATION_COPY;
    if (operations.containsAny({ WebCore::DragOperation::Move, WebCore::DragOperation::Generic }))
        result |= WEBKIT_DRAG_OPERATION_MOVE;
    if (operations.contains(WebCore::DragOperation::Link))
        result |= WEBKIT_DRAG_OPERATION_LINK;
    return static_cast<WebKitDragOperation>(result);
}

static OptionSet<WebCore::DragOperation> toWebCoreDragOperations(WebKitDragOperation operations)
{
    OptionSet<WebCore::DragOperation> result;
    if (operations & WEBKIT_DRAG_OPERATION_COPY)
        result.add(WebCore::DragOperation::Copy);
    if (operations & WEBKIT_DRAG_OPERATION_MOVE)
        result.add({ WebCore::DragOperation::Move, WebCore::DragOperation::Generic });
    if (operations & WEBKIT_DRAG_OPERATION_LINK)
        result.add(WebCore::DragOperation::Link);
    return result;
}

static std::optional<WebCore::SelectionData> toSelectionData(WPEClipboardContent* content)
{
    if (!content)
        return std::nullopt;
    return WKWPE::selectionDataFromClipboardContent(content);
}

void createDragSignals(WebKitWebViewClass* webViewClass)
{
    /**
     * WebKitWebView::start-drag:
     * @web_view: the #WebKitWebView on which the signal is emitted
     * @content: the data dragged, as a #WPEClipboardContent
     * @image: (nullable): a #WebKitImage to show under the pointer, in device pixels
     * @hotspot_x: the horizontal position of the pointer in @image, in logical pixels
     * @hotspot_y: the vertical position of the pointer in @image, in logical pixels
     * @operations: the #WebKitDragOperation flags allowed by the page
     *
     * This signal is emitted when the user starts dragging something of the page, such as an
     * image, a link or the selection. Handle it to carry out the drag with the windowing
     * system, so the data can be dropped on other applications.
     *
     * If it's handled, @web_view doesn't follow the pointer until webkit_web_view_drag_end()
     * is called. Use webkit_web_view_drag_update(), webkit_web_view_drag_leave() and
     * webkit_web_view_drag_drop() while the drag is over the view. Otherwise the drag only
     * happens inside @web_view, without an image.
     *
     * Returns: %TRUE if the drag is carried out by the application.
     *
     * Since: 2.54
     */
    dragSignals[START_DRAG] = g_signal_new(
        "start-drag",
        G_TYPE_FROM_CLASS(webViewClass),
        G_SIGNAL_RUN_LAST,
        0,
        g_signal_accumulator_true_handled, nullptr,
        g_cclosure_marshal_generic,
        G_TYPE_BOOLEAN, 5,
        WPE_TYPE_CLIPBOARD_CONTENT,
        WEBKIT_TYPE_IMAGE,
        G_TYPE_INT,
        G_TYPE_INT,
        WEBKIT_TYPE_DRAG_OPERATION);

    /**
     * WebKitWebView::drag-operation-changed:
     * @web_view: the #WebKitWebView on which the signal is emitted
     *
     * This signal is emitted when what the page would do with the data dragged over it changes.
     * See webkit_web_view_get_drag_operation().
     *
     * Since: 2.54
     */
    dragSignals[DRAG_OPERATION_CHANGED] = g_signal_new(
        "drag-operation-changed",
        G_TYPE_FROM_CLASS(webViewClass),
        G_SIGNAL_RUN_LAST,
        0,
        nullptr, nullptr,
        g_cclosure_marshal_VOID__VOID,
        G_TYPE_NONE, 0);
}

bool webkitWebViewStartDrag(WebKitWebView* webView, const WebCore::SelectionData& selectionData, OptionSet<WebCore::DragOperation> operations, RefPtr<WebCore::ShareableBitmap>&& bitmap, const WebCore::IntPoint& hotspot)
{
    if (!webkit_web_view_get_wpe_view(webView))
        return false;

    GRefPtr<WebKitImage> image;
    if (bitmap) {
        RELEASE_ASSERT(bitmap->bytesPerRow() <= std::numeric_limits<guint>::max());
        // Copied: the page could still write in the shared memory.
        GRefPtr<GBytes> bytes = adoptGRef(g_bytes_new(bitmap->span().data(), bitmap->span().size()));
        image = adoptGRef(webkitImageNew(bitmap->size().width(), bitmap->size().height(), bitmap->bytesPerRow(), WTF::move(bytes)));
    }

    auto content = WKWPE::clipboardContentFromSelectionData(selectionData);
    gboolean handled = FALSE;
    g_signal_emit(webView, dragSignals[START_DRAG], 0, content.get(), image.get(), hotspot.x(), hotspot.y(), toWebKitDragOperation(operations), &handled);
    return handled;
}

void webkitWebViewDragOperationDidChange(WebKitWebView* webView)
{
    g_signal_emit(webView, dragSignals[DRAG_OPERATION_CHANGED], 0);
}

/**
 * webkit_web_view_drag_update:
 * @web_view: a #WebKitWebView
 * @content: (nullable): the data dragged, or %NULL for the drag started by @web_view
 * @x: the horizontal position of the pointer in @web_view
 * @y: the vertical position of the pointer in @web_view
 * @operations: the #WebKitDragOperation flags allowed by the source
 *
 * Tell @web_view that a drag entered it, or moved over it.
 *
 * Only pass the data of other applications in @content: the page can read the files listed
 * in its `text/uri-list` once they're dropped.
 *
 * Since: 2.54
 */
void webkit_web_view_drag_update(WebKitWebView* webView, WPEClipboardContent* content, gint x, gint y, WebKitDragOperation operations)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));

    webkitWebViewGetView(webView).dragUpdated(toSelectionData(content), { x, y }, toWebCoreDragOperations(operations));
}

/**
 * webkit_web_view_drag_leave:
 * @web_view: a #WebKitWebView
 *
 * Tell @web_view that a drag left it without being dropped.
 *
 * Since: 2.54
 */
void webkit_web_view_drag_leave(WebKitWebView* webView)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));

    webkitWebViewGetView(webView).dragExited();
}

/**
 * webkit_web_view_drag_drop:
 * @web_view: a #WebKitWebView
 * @content: (nullable): the data dragged, or %NULL for the drag started by @web_view
 * @x: the horizontal position of the pointer in @web_view
 * @y: the vertical position of the pointer in @web_view
 * @operations: the #WebKitDragOperation flags allowed by the source
 *
 * Drop the data on the page, see webkit_web_view_drag_update(). If the drag was started by
 * @web_view, webkit_web_view_drag_end() must also be called afterwards.
 *
 * Since: 2.54
 */
void webkit_web_view_drag_drop(WebKitWebView* webView, WPEClipboardContent* content, gint x, gint y, WebKitDragOperation operations)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));

    webkitWebViewGetView(webView).dragDropped(toSelectionData(content), { x, y }, toWebCoreDragOperations(operations));
}

/**
 * webkit_web_view_drag_end:
 * @web_view: a #WebKitWebView
 * @x: the horizontal position of the pointer in @web_view
 * @y: the vertical position of the pointer in @web_view
 * @operation: what was done with the data, or %WEBKIT_DRAG_OPERATION_NONE if it was cancelled
 *
 * End the drag started by @web_view, see #WebKitWebView::start-drag.
 *
 * Since: 2.54
 */
void webkit_web_view_drag_end(WebKitWebView* webView, gint x, gint y, WebKitDragOperation operation)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));

    webkitWebViewGetView(webView).dragEnded({ x, y }, toWebCoreDragOperations(operation));
}

/**
 * webkit_web_view_get_drag_operation:
 * @web_view: a #WebKitWebView
 *
 * Get what the page would do with the data dragged over it if it was dropped now.
 *
 * Returns: a #WebKitDragOperation, %WEBKIT_DRAG_OPERATION_NONE if the page doesn't take it.
 *
 * Since: 2.54
 */
WebKitDragOperation webkit_web_view_get_drag_operation(WebKitWebView* webView)
{
    g_return_val_if_fail(WEBKIT_IS_WEB_VIEW(webView), WEBKIT_DRAG_OPERATION_NONE);

    auto operation = webkitWebViewGetView(webView).dragOperation();
    return operation ? toWebKitDragOperation(*operation) : WEBKIT_DRAG_OPERATION_NONE;
}
#endif // ENABLE(DRAG_SUPPORT)
#endif

/**
 * webkit_web_view_set_obscured_content_insets:
 * @web_view: a #WebKitWebView
 * @top: the inset at the top
 * @right: the inset at the right
 * @bottom: the inset at the bottom
 * @left: the inset at the left
 *
 * Sets how much of each edge of @web_view is covered by the application, e.g. with a translucent toolbar.
 *
 * The page is laid out in what's left, but its contents are also drawn below the covered edges as it's scrolled.
 */
void webkit_web_view_set_obscured_content_insets(WebKitWebView* webView, guint top, guint right, guint bottom, guint left)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));

    // What's covered shows the background of the page, before it's scrolled there.
    auto& page = webkitWebViewGetPage(webView);
    page.setBackgroundExtendsBeyondPage(top || right || bottom || left);
    page.setObscuredContentInsets({ static_cast<float>(top), static_cast<float>(right), static_cast<float>(bottom), static_cast<float>(left) });
}

/**
 * webkit_web_view_pinch_update:
 * @web_view: a #WebKitWebView
 * @scale: the distance between the fingers, relative to when the pinch started
 * @x: the X coordinate of the pinch in the view
 * @y: the Y coordinate of the pinch in the view
 *
 * Tells @web_view that two fingers are pinching over it. The first call starts the pinch, and
 * webkit_web_view_pinch_end() must be called when they're lifted.
 *
 * As in other browsers, the page gets wheel events with the control key. If it doesn't prevent the first one, it's zoomed
 * around the fingers without changing its layout (see webkit_web_view_get_magnification()).
 */
void webkit_web_view_pinch_update(WebKitWebView* webView, gdouble scale, gdouble x, gdouble y)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));
    g_return_if_fail(std::isfinite(scale) && scale > 0);

    webkitWebViewGetView(webView).pinchZoom().update(scale, { static_cast<float>(x), static_cast<float>(y) });
}

/**
 * webkit_web_view_pinch_end:
 * @web_view: a #WebKitWebView
 *
 * Ends the pinch of webkit_web_view_pinch_update(). It does nothing if there wasn't any.
 */
void webkit_web_view_pinch_end(WebKitWebView* webView)
{
    g_return_if_fail(WEBKIT_IS_WEB_VIEW(webView));

    webkitWebViewGetView(webView).pinchZoom().end();
}

/**
 * webkit_web_view_get_theme_color:
 * @web_view: a #WebKitWebView
 * @color: (out): a #WebKitColor to fill in with the theme color
 *
 * Gets the theme color that is specified by the content in the @web_view.
 * If the @web_view doesn't have a theme color it will fill the @color
 * with transparent black content.
 *
 * Returns: Whether the currently loaded page defines a theme color.
 *
 * Since: 2.50
 */
gboolean webkit_web_view_get_theme_color(WebKitWebView* webView, WebKitColor* color)
{
    g_return_val_if_fail(WEBKIT_IS_WEB_VIEW(webView), FALSE);
    auto& page = webkitWebViewGetPage(webView);

    if (!page.themeColor().isValid()) {
        WebCore::Color tmpColor(WebCore::Color::transparentBlack);
        webkitColorFillFromWebCoreColor(tmpColor, color);
        return FALSE;
    }

    webkitColorFillFromWebCoreColor(page.themeColor(), color);
    return TRUE;
}
