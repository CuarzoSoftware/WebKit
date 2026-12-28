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

#include "config.h"
#include "PinchZoom.h"

#include "DrawingAreaProxy.h"
#include "WebEventModifier.h"
#include "WebPageProxy.h"
#include "WebWheelEvent.h"
#include <cmath>
#include <wtf/MonotonicTime.h>

namespace WebKit {
using namespace WebCore;

Ref<PinchZoom> PinchZoom::create(WebPageProxy& page)
{
    return adoptRef(*new PinchZoom(page));
}

PinchZoom::PinchZoom(WebPageProxy& page)
    : m_page(page)
{
}

void PinchZoom::update(double scale, FloatPoint position)
{
    // The previous pinch ended before the page answered.
    if (m_state == State::Offered && m_ended)
        return;

    if (m_state == State::Idle) {
        // The fingers have only moved.
        if (scale == 1)
            return;

        m_offeredScale = 1;
        m_ended = false;
        m_gesture++;
    }

    m_scale = scale;
    m_position = position;

    switch (m_state) {
    case State::Idle:
        m_state = State::Offered;
        offer();
        break;
    case State::Page:
        offer();
        break;
    case State::Zooming:
        zoom();
        break;
    case State::Offered:
    case State::Ignored:
        break;
    }
}

void PinchZoom::end()
{
    switch (m_state) {
    case State::Offered:
        m_ended = true;
        return;
    case State::Zooming:
        commit();
        break;
    case State::Idle:
    case State::Page:
    case State::Ignored:
        break;
    }

    m_state = State::Idle;
}

void PinchZoom::pageDidChange()
{
    if (m_state == State::Idle)
        return;

    m_state = m_state == State::Offered && m_ended ? State::Idle : State::Ignored;
    m_gesture++;
}

void PinchZoom::offer()
{
    RefPtr page = m_page.get();
    if (!page)
        return;

    // The same delta as in Chromium, which is what pages expect.
    FloatSize delta { 0, static_cast<float>(100 * std::log(m_scale / m_offeredScale)) };
    m_offeredScale = m_scale;

    auto position = roundedIntPoint(m_position);
    WebWheelEvent event({ WebEventType::Wheel, { WebEventModifier::ControlKey }, MonotonicTime::now() }, position, position, delta, delta,
        WebWheelEvent::Granularity::ScrollByPixelWheelEvent, WebWheelEvent::Phase::None, WebWheelEvent::Phase::None, true);

    page->handleWheelEventWithoutScrolling(event, [weakThis = WeakPtr { *this }, gesture = m_gesture](bool prevented) {
        RefPtr protectedThis = weakThis.get();
        if (protectedThis && protectedThis->m_gesture == gesture)
            protectedThis->offered(prevented);
    });
}

void PinchZoom::offered(bool prevented)
{
    // Only the first answer decides.
    if (m_state != State::Offered)
        return;

    if (prevented) {
        // What the fingers did in the meantime.
        if (m_scale != m_offeredScale)
            offer();
        m_state = m_ended ? State::Idle : State::Page;
        return;
    }

    m_state = State::Zooming;
    zoom();

    if (m_ended)
        end();
}

void PinchZoom::zoom()
{
    if (RefPtr page = m_page.get()) {
        if (RefPtr drawingArea = page->drawingArea())
            drawingArea->adjustTransientZoom(m_scale, m_position, m_position);
    }
}

void PinchZoom::commit()
{
    if (RefPtr page = m_page.get()) {
        if (RefPtr drawingArea = page->drawingArea())
            drawingArea->commitTransientZoom(m_scale, m_position);
    }
}

} // namespace WebKit
