/*
 *  Copyright (C) 2019-2022 Igalia S.L. All rights reserved.
 *  Copyright (C) 2022 Metrological Group B.V.
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2 of the License, or (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Lesser General Public License for more details.
 *
 *  You should have received a copy of the GNU Lesser General Public
 *  License along with this library; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#include "config.h"
#include "GStreamerRtpTransceiverBackend.h"

#if ENABLE(WEB_RTC) && USE(GSTREAMER_WEBRTC)

#include "ExceptionOr.h"
#include "GStreamerRtpReceiverBackend.h"
#include "GStreamerRtpSenderBackend.h"
#include "GStreamerWebRTCUtils.h"
#include "RTCRtpCodec.h"
#include <wtf/TZoneMallocInlines.h>
#include <wtf/glib/GMallocString.h>
#include <wtf/glib/GUniquePtr.h>

GST_DEBUG_CATEGORY(webkit_webrtc_transceiver_debug);
#define GST_CAT_DEFAULT webkit_webrtc_transceiver_debug

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(GStreamerRtpTransceiverBackend);

GStreamerRtpTransceiverBackend::GStreamerRtpTransceiverBackend(GRefPtr<GstWebRTCRTPTransceiver>&& rtcTransceiver)
    : m_rtcTransceiver(WTF::move(rtcTransceiver))
{
    static std::once_flag debugRegisteredFlag;
    std::call_once(debugRegisteredFlag, [] {
        GST_DEBUG_CATEGORY_INIT(webkit_webrtc_transceiver_debug, "webkitwebrtcrtptransceiver", 0, "WebKit WebRTC RTP transceiver");
    });

    GstWebRTCKind kind;
    g_object_get(m_rtcTransceiver.get(), "kind", &kind, nullptr);

    // FIXME: The ulp/red encoders drop MID extension headers. See also:
    // https://gitlab.freedesktop.org/gstreamer/gstreamer/-/issues/923
    // gst_util_set_object_arg(G_OBJECT(m_rtcTransceiver.get()), "fec-type", "ulp-red");

    // Enable nack only for video transceivers, so that RTX payloads are not signaled in SDP
    // offer/answer. Those are confusing some media servers... Internally webrtcbin will always
    // setup RTX, RED and FEC anyway.
    if (kind != GST_WEBRTC_KIND_VIDEO)
        return;

    g_object_set(m_rtcTransceiver.get(), "do-nack", TRUE, nullptr);
}

UniqueRef<GStreamerRtpReceiverBackend> GStreamerRtpTransceiverBackend::createReceiverBackend()
{
    return WTF::makeUniqueRef<GStreamerRtpReceiverBackend>(GRefPtr(m_rtcTransceiver));
}

Ref<GStreamerRtpSenderBackend> GStreamerRtpTransceiverBackend::createSenderBackend(WeakPtr<GStreamerPeerConnectionBackend>&& backend, GStreamerRtpSenderBackend::Source&& source, GUniquePtr<GstStructure>&& initData)
{
    GRefPtr<GstWebRTCRTPSender> sender;
    g_object_get(m_rtcTransceiver.get(), "sender", &sender.outPtr(), nullptr);
    return GStreamerRtpSenderBackend::create(WTF::move(backend), WTF::move(sender), WTF::move(source), WTF::move(initData));
}

RTCRtpTransceiverDirection GStreamerRtpTransceiverBackend::direction() const
{
    // Pages can still ask once the connection is closed.
    if (!m_rtcTransceiver)
        return RTCRtpTransceiverDirection::Stopped;

    GstWebRTCRTPTransceiverDirection gstDirection;
    g_object_get(m_rtcTransceiver.get(), "direction", &gstDirection, nullptr);
    return toRTCRtpTransceiverDirection(gstDirection);
}

std::optional<RTCRtpTransceiverDirection> GStreamerRtpTransceiverBackend::currentDirection() const
{
    if (!m_rtcTransceiver)
        return RTCRtpTransceiverDirection::Stopped;

    GstWebRTCRTPTransceiverDirection gstDirection;
    g_object_get(m_rtcTransceiver.get(), "current-direction", &gstDirection, nullptr);
    if (!gstDirection)
        return { };

    return toRTCRtpTransceiverDirection(gstDirection);
}

void GStreamerRtpTransceiverBackend::setDirection(RTCRtpTransceiverDirection direction)
{
    if (!m_rtcTransceiver)
        return;

    auto gstDirection = fromRTCRtpTransceiverDirection(direction);
#ifndef GST_DISABLE_GST_DEBUG
    auto directionString = GMallocString::unsafeAdoptFromUTF8(g_enum_to_string(GST_TYPE_WEBRTC_RTP_TRANSCEIVER_DIRECTION, gstDirection));
    GST_DEBUG_OBJECT(m_rtcTransceiver.get(), "Setting direction to %s", directionString.utf8());
#endif
    g_object_set(m_rtcTransceiver.get(), "direction", gstDirection, nullptr);
}

String GStreamerRtpTransceiverBackend::mid()
{
    if (!m_rtcTransceiver)
        return { };

    GUniqueOutPtr<char> mid;
    g_object_get(m_rtcTransceiver.get(), "mid", &mid.outPtr(), nullptr);
    return String::fromUTF8(mid.get());
}

void GStreamerRtpTransceiverBackend::stop()
{
    // Ideally we should also stop webrtcbin transceivers but it's not supported yet.
    m_isStopped = true;
}

bool GStreamerRtpTransceiverBackend::stopped() const
{
    // Ideally this should be queried on webrtcbin, but its transceivers can't be stopped yet.
    return m_isStopped;
}

[[nodiscard]] static inline ExceptionOr<GRefPtr<GstCaps>> toRtpCodecCapability(const RTCRtpCodec& codec, const String& msid)
{
    if (!codec.mimeType.startsWith("video/"_s) && !codec.mimeType.startsWith("audio/"_s))
        return Exception { ExceptionCode::InvalidModificationError, "RTCRtpCodec bad mimeType"_s };

    auto components = codec.mimeType.split('/');
    const auto mediaType = components[0];
    const auto codecName = components[1];

    GRefPtr caps = adoptGRef(gst_caps_new_simple("application/x-rtp", "media", G_TYPE_STRING, mediaType.ascii().data(), "encoding-name", G_TYPE_STRING, codecName.ascii().data(), "clock-rate", G_TYPE_INT, codec.clockRate, nullptr));
    if (codec.channels && *codec.channels > 1)
        gst_caps_set_simple(caps.get(), "encoding-params", G_TYPE_STRING, makeString(*codec.channels).ascii().data(), nullptr);

    if (!codec.sdpFmtpLine.isEmpty()) {
        // Forward each fmtp attribute as <fmtp-name> in the caps so that the downstream
        // webkitvideoencoder can take those into account when configuring the encoder. For instance
        // VP9 profile 2 requires a 10bit pixel input format, so a conversion might be needed just
        // before encoding. This is taken care of in the webkitvideoencoder itself.
        for (auto& attribute : codec.sdpFmtpLine.split(';')) {
            if (!attribute.contains('='))
                continue;
            auto components = attribute.split('=');
            if (components.size() < 2) [[unlikely]]
                continue;
            gst_caps_set_simple(caps.get(), components[0].ascii().data(), G_TYPE_STRING, components[1].ascii().data(), nullptr);
        }
    }

    if (!msid.isEmpty())
        gst_caps_set_simple(caps.get(), "a-msid", G_TYPE_STRING, msid.ascii().data(), nullptr);

    GST_DEBUG("Codec capability: %" GST_PTR_FORMAT, caps.get());
    return caps;
}

ExceptionOr<void> GStreamerRtpTransceiverBackend::setCodecPreferences(const Vector<RTCRtpCodec>& codecs)
{
    GRefPtr<GstCaps> currentCaps;
    g_object_get(m_rtcTransceiver.get(), "codec-preferences", &currentCaps.outPtr(), nullptr);
    GST_TRACE_OBJECT(m_rtcTransceiver.get(), "Current codec preferences: %" GST_PTR_FORMAT, currentCaps.get());

    // Remember all the codecs the transceiver can use, to be able to go back to them and to keep their payload types.
    if (currentCaps && !gst_caps_is_any(currentCaps.get()))
        m_allCodecs = m_allCodecs ? adoptGRef(gst_caps_merge(m_allCodecs.leakRef(), gst_caps_ref(currentCaps.get()))) : currentCaps;

    if (codecs.isEmpty()) {
        GST_DEBUG_OBJECT(m_rtcTransceiver.get(), "Going back to the default codec preferences");
        if (m_allCodecs)
            g_object_set(m_rtcTransceiver.get(), "codec-preferences", m_allCodecs.get(), nullptr);
        return { };
    }

    PayloadTypeAllocator payloadTypes;
    payloadTypes.addCodecs(m_allCodecs.get());

    String msid;
    std::optional<unsigned> ssrc;
    HashMap<String, String> extensions;
    if (currentCaps && gst_caps_get_size(currentCaps.get()) > 0) {
        auto structure = gst_caps_get_structure(currentCaps.get(), 0);
        if (auto msIdValue = gstStructureGetString(structure, "a-msid"_s))
            msid = msIdValue.span();
        ssrc = gstStructureGet<unsigned>(structure, "ssrc"_s);

        gstStructureForeach(structure, [&](auto id, const auto& value) -> bool {
            auto key = gstIdToString(id);
            if (!key.startsWith("extmap-"_s) && !key.startsWith("rid-"_s) && key != "a-simulcast"_s)
                return true;
            if (!G_VALUE_HOLDS_STRING(value))
                return true;

            extensions.add(key, byteCast<char8_t>(unsafeSpan(g_value_get_string(value))));
            return true;
        });
    }

    GRefPtr gstCodecs = adoptGRef(gst_caps_new_empty());
    for (auto& codec : codecs) {
        auto result = toRtpCodecCapability(codec, msid);
        if (result.hasException())
            return result.releaseException();

        auto codecCaps = result.releaseReturnValue();
        auto payloadType = payloadTypes.knownPayloadType(gst_caps_get_structure(codecCaps.get(), 0));
        if (!payloadType) {
            GST_WARNING_OBJECT(m_rtcTransceiver.get(), "Ignoring a codec that is not in the capabilities: %" GST_PTR_FORMAT, codecCaps.get());
            continue;
        }
        gst_caps_set_simple(codecCaps.get(), "payload", G_TYPE_INT, *payloadType, nullptr);
        if (ssrc)
            gst_caps_set_simple(codecCaps.get(), "ssrc", G_TYPE_UINT, *ssrc, nullptr);

        // Restore extensions data on the first codec. It might be useful to do in the others too.
        if (!extensions.isEmpty()) {
            for (auto& [extensionId, url] : extensions)
                gst_caps_set_simple(codecCaps.get(), extensionId.ascii().data(), G_TYPE_STRING, url.ascii().data(), nullptr);
            extensions.clear();
        }
        gst_caps_append(gstCodecs.get(), codecCaps.leakRef());
    }
    if (gst_caps_is_empty(gstCodecs.get()))
        return Exception { ExceptionCode::InvalidModificationError, "None of the codecs is in the capabilities"_s };

    GST_DEBUG_OBJECT(m_rtcTransceiver.get(), "Setting codec preferences to %" GST_PTR_FORMAT, gstCodecs.get());
    g_object_set(m_rtcTransceiver.get(), "codec-preferences", gstCodecs.get(), nullptr);
    return { };
}

void GStreamerRtpTransceiverBackend::tearDown()
{
    m_rtcTransceiver.clear();
}

#undef GST_CAT_DEFAULT

} // namespace WebCore

#endif // ENABLE(WEB_RTC) && USE(GSTREAMER_WEBRTC)
