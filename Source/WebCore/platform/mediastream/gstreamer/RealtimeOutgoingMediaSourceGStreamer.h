/*
 *  Copyright (C) 2017-2022 Igalia S.L. All rights reserved.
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

#pragma once

#if USE(GSTREAMER_WEBRTC)

#include "GRefPtrGStreamer.h"
#include "GStreamerRTPPacketizer.h"
#include "GStreamerWebRTCUtils.h"
#include "MediaStreamTrackPrivate.h"
#include "RTCRtpCapabilities.h"

#include <wtf/ThreadSafeRefCounted.h>

namespace WebCore {

class MediaStreamTrack;

class RealtimeOutgoingMediaSourceGStreamer : public ThreadSafeRefCountedAndCanMakeThreadSafeWeakPtr<RealtimeOutgoingMediaSourceGStreamer, WTF::DestructionThread::Main>, public MediaStreamTrackPrivateObserver {
public:
    ~RealtimeOutgoingMediaSourceGStreamer();
    void start();

    using StoppedCallback = Function<void()>;
    void stop(StoppedCallback&&);

    void ref() const final { ThreadSafeRefCountedAndCanMakeThreadSafeWeakPtr::ref(); }
    void deref() const final { ThreadSafeRefCountedAndCanMakeThreadSafeWeakPtr::deref(); }

    const RefPtr<MediaStreamTrackPrivate>& track() const { return m_track; }

    // The SSRC of the (first) stream sent. It's known from the start, as webrtcbin has to put it in the session descriptions,
    // which are created before the packetizers.
    uint32_t ssrc() const { return m_ssrc; }

    void setMediaStreamID(const String& mediaStreamId) { m_mediaStreamId = mediaStreamId; }
    const String& mediaStreamID() const LIFETIME_BOUND { return m_mediaStreamId; }
    const GRefPtr<GstCaps>& allowedCaps() const;
    [[nodiscard]] GRefPtr<GstCaps> rtpCaps() const;

    void link();
    const GRefPtr<GstPad>& pad() const { return m_webrtcSinkPad; }
    void setSinkPad(GRefPtr<GstPad>&&);

    GRefPtr<GstWebRTCRTPSender> sender() const { return m_sender; }
    GRefPtr<GstElement> bin() const { return m_bin; }

    bool configurePacketizers(GRefPtr<GstCaps>&&);

    GUniquePtr<GstStructure> parameters();
    virtual void setInitialParameters(GUniquePtr<GstStructure>&&);
    void setParameters(GUniquePtr<GstStructure>&&);

    // Some pages ask for simulcast by adding SSRC groups to the local description, which is not supported: only the first of
    // the streams is sent. The page takes it for the smallest one, but it has to be the one with the full size.
    void setIsOnlySimulcastLayer();

    void configure(GRefPtr<GstCaps>&&);

    // An offer lists every codec, the answer tells which ones the other side takes. The source doesn't send anything until
    // startWithNegotiatedCodecs() is called with these, in order of preference.
    void waitForAnswer();
    void startWithNegotiatedCodecs(GRefPtr<GstCaps>&&);

    [[nodiscard]] GUniquePtr<GstStructure> stats();

    [[nodiscard]] GUniquePtr<GstStructure> mediaCaptureStats();

    [[nodiscard]] virtual GRefPtr<GstPad> outgoingSourcePad() const = 0;
    virtual RefPtr<GStreamerRTPPacketizer> createPacketizer(RefPtr<UniqueSSRCGenerator>, const GstStructure*, GUniquePtr<GstStructure>&&) = 0;

    void replaceTrack(const RefPtr<MediaStreamTrack>&);

    void teardown();

    virtual void dispatchBitrateRequest(uint32_t bitrate) = 0;

    RealtimeMediaSource::Type type() const;

    void setRtpHeaderExtensionMapping(RTPHeaderExtensionMapping mapping) { m_rtpHeaderExtensionMapping = mapping; }

protected:
    enum Type {
        Audio,
        Video
    };
    explicit RealtimeOutgoingMediaSourceGStreamer(Type, const RefPtr<UniqueSSRCGenerator>&, const String& mediaStreamId, MediaStreamTrack&);
    explicit RealtimeOutgoingMediaSourceGStreamer(Type, const RefPtr<UniqueSSRCGenerator>&);

    void initializeSourceFromTrackPrivate();
    virtual void sourceEnabledChanged();

    bool isStopped() const { return m_isStopped; }

    bool linkPacketizer(RefPtr<GStreamerRTPPacketizer>&&);

    Type m_type;
    String m_mediaStreamId;
    String m_trackId;
    String m_mid;

    bool m_enabled { true };
    bool m_muted { false };
    bool m_isStopped { true };
    bool m_isWaitingForAnswer { false };
    RefPtr<MediaStreamTrackPrivate> m_track;
    GRefPtr<GstElement> m_bin;
    GRefPtr<GstElement> m_inputSelector;
    GRefPtr<GstElement> m_fallbackSource;
    GRefPtr<GstElement> m_outgoingSource;
    GRefPtr<GstElement> m_tee;
    GRefPtr<GstElement> m_rtpFunnel;
    GRefPtr<GstElement> m_rtpCapsfilter;
    mutable GRefPtr<GstCaps> m_allowedCaps;
    GRefPtr<GstWebRTCRTPTransceiver> m_transceiver;
    GRefPtr<GstWebRTCRTPSender> m_sender;
    GRefPtr<GstPad> m_webrtcSinkPad;
    RefPtr<UniqueSSRCGenerator> m_ssrcGenerator;
    uint32_t m_ssrc;
    bool m_isOnlySimulcastLayer { false };
    GUniquePtr<GstStructure> m_parameters;
    RTPHeaderExtensionMapping m_rtpHeaderExtensionMapping;
    Vector<RefPtr<GStreamerRTPPacketizer>> m_packetizers;

private:
    void initialize();

    void sourceMutedChanged();

    void stopOutgoingSource(StoppedCallback&&);
    void removeOutgoingSource();

    virtual RTCRtpCapabilities rtpCapabilities() const = 0;
    void codecPreferencesChanged();
    bool replacePacketizers(GRefPtr<GstCaps>&&);

    // MediaStreamTrackPrivateObserver API
    void trackMutedChanged(MediaStreamTrackPrivate&) override { sourceMutedChanged(); }
    void trackEnabledChanged(MediaStreamTrackPrivate&) override { sourceEnabledChanged(); }
    void trackSettingsChanged(MediaStreamTrackPrivate&) override { initializeSourceFromTrackPrivate(); }
    void trackEnded(MediaStreamTrackPrivate&) override { }

    void checkMid();

    struct ExtensionLookupResults {
        bool hasRtpStreamIdExtension { false };
        bool hasRtpRepairedStreamIdExtension { false };
        bool hasMidExtension { false };
        int lastIdentifier { 0 };
    };
    ExtensionLookupResults lookupRtpExtensions(const GstStructure*);

    void startUpdatingStats();
    void stopUpdatingStats();

    RefPtr<GStreamerRTPPacketizer> getPacketizerForRid(const String&);
    void adaptEncoding(GstStructure*) const;

};

} // namespace WebCore

#endif // USE(GSTREAMER_WEBRTC)
