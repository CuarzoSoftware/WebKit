/*
 * Copyright (C) 2026 Eduardo Hopperdietzel
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#pragma once

#include <WebCore/FloatPoint.h>
#include <wtf/RefCountedAndCanMakeWeakPtr.h>
#include <wtf/WeakPtr.h>

namespace WebKit {

class WebPageProxy;

// Pinches of a touchpad. Like in other browsers, the page is first offered a wheel event with the control key, so the ones
// with a zoom of their own (e.g. maps) use it. If it isn't prevented, the pinch zooms the page around the fingers.
class PinchZoom final : public RefCountedAndCanMakeWeakPtr<PinchZoom> {
public:
    static Ref<PinchZoom> create(WebPageProxy&);

    // The scale is relative to the beginning of the pinch, and the position is in the view.
    void update(double scale, WebCore::FloatPoint);
    void end();

    // The page was replaced by another one: what's left of the pinch isn't for it.
    void pageDidChange();

private:
    explicit PinchZoom(WebPageProxy&);

    enum class State : uint8_t {
        Idle,
        Offered, // Waits for the answer of the page
        Page, // It handles the pinch
        Zooming,
        Ignored
    };

    void offer();
    void offered(bool prevented);
    void zoom();
    void commit();

    WeakPtr<WebPageProxy> m_page;
    State m_state { State::Idle };
    bool m_ended { false };
    double m_scale { 1 };
    double m_offeredScale { 1 };
    WebCore::FloatPoint m_position;
    uint64_t m_gesture { 0 };
};

} // namespace WebKit
