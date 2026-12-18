// Streaming MPEG audio for the PUNT sound mixer.
#include <algorithm>
#include <climits>
#include <cstring>
#include <new>
#include "mad.h"
#include "vaudio/ivaudio.h"

class CMadStream final : public IAudioStream
{
public:
    explicit CMadStream(IAudioStreamEvent *source) : m_source(source)
    {
        mad_stream_init(&m_stream);
        mad_frame_init(&m_frame);
        mad_synth_init(&m_synth);
    }

    ~CMadStream() override
    {
        mad_synth_finish(&m_synth);
        mad_frame_finish(&m_frame);
        mad_stream_finish(&m_stream);
    }

    bool Start()
    {
        if (!NextFrame()) return false;
        m_rate = m_synth.pcm.samplerate;
        m_channels = m_synth.pcm.channels;
        return m_rate && (m_channels == 1 || m_channels == 2);
    }

    int GetOutputBits() override { return 16; }
    int GetOutputRate() override { return m_rate; }
    int GetOutputChannels() override { return m_channels; }

    int Decode(void *buffer, unsigned size) override
    {
        unsigned written = 0;
        auto out = static_cast<unsigned char *>(buffer);
        const unsigned stride = 2 * m_channels;
        while (stride && size - written >= stride)
        {
            if (m_sample >= m_synth.pcm.length && !NextFrame()) break;
            if (m_synth.pcm.channels != m_channels || m_synth.pcm.samplerate != m_rate) break;
            for (int channel = 0; channel < m_channels; ++channel)
            {
                const auto input = m_synth.pcm.samples[channel][m_sample];
                const int clipped = std::clamp<int>(input, -MAD_F_ONE, MAD_F_ONE - 1);
                const short sample = short(clipped >> (MAD_F_FRACBITS - 15));
                memcpy(out + written, &sample, sizeof(sample));
                written += sizeof(sample);
            }
            ++m_sample;
        }
        return int(written);
    }

    unsigned GetPosition() override
    {
        return m_stream.this_frame ? m_begin + unsigned(m_stream.this_frame - m_buffer) : m_begin;
    }

    void SetPosition(unsigned position) override
    {
        if (position > INT_MAX) return;
        mad_frame_finish(&m_frame);
        mad_stream_finish(&m_stream);
        mad_stream_init(&m_stream);
        mad_frame_init(&m_frame);
        mad_synth_init(&m_synth);
        m_sample = m_synth.pcm.length = 0;
        m_begin = position;
        m_size = 0;
        m_eof = false;
    }

private:
    bool Refill()
    {
        if (m_eof) return false;
        unsigned used = m_size;
        if (m_stream.next_frame)
            used = std::min(m_size, unsigned(m_stream.next_frame - m_buffer));
        m_begin += used;
        m_size -= used;
        if (m_size) memmove(m_buffer, m_buffer + used, m_size);
        const unsigned wanted = kCapacity - m_size;
        if (!wanted || m_begin > INT_MAX - kCapacity) return false;
        int n = m_source->StreamRequestData(m_buffer + m_size, wanted, m_begin + m_size);
        if (n < 0 || unsigned(n) > wanted) return false;
        m_size += n;
        m_eof = unsigned(n) < wanted;
        if (m_eof) memset(m_buffer + m_size, 0, MAD_BUFFER_GUARD);
        if (!m_size) return false;
        mad_stream_buffer(&m_stream, m_buffer, m_size + (m_eof ? MAD_BUFFER_GUARD : 0));
        return true;
    }

    bool NextFrame()
    {
        if (!m_stream.buffer && !Refill()) return false;
        while (mad_frame_decode(&m_frame, &m_stream) != 0)
        {
            if (m_stream.error == MAD_ERROR_BUFLEN)
            {
                if (!Refill()) return false;
            }
            else if (!MAD_RECOVERABLE(m_stream.error)) return false;
        }
        mad_synth_frame(&m_synth, &m_frame);
        m_sample = 0;
        return m_synth.pcm.length > 0;
    }

    static constexpr unsigned kCapacity = 16384;
    IAudioStreamEvent *m_source;
    mad_stream m_stream{};
    mad_frame m_frame{};
    mad_synth m_synth{};
    unsigned char m_buffer[kCapacity + MAD_BUFFER_GUARD];
    unsigned m_begin = 0, m_size = 0, m_sample = 0, m_rate = 0;
    int m_channels = 0;
    bool m_eof = false;
};

class CMadAudio final : public IVAudio
{
public:
    IAudioStream *CreateMP3StreamDecoder(IAudioStreamEvent *source) override
    {
        if (!source) return nullptr;
        auto stream = new (std::nothrow) CMadStream(source);
        if (stream && stream->Start()) return stream;
        delete stream;
        return nullptr;
    }
    void DestroyMP3StreamDecoder(IAudioStream *stream) override { delete stream; }
    void *CreateMilesAudioEngine() override { return nullptr; }
    void DestroyMilesAudioEngine(void *) override {}
};

extern "C" __declspec(dllexport) void *CreateInterface(const char *name, int *status)
{
    IVAudio *audio = name && !strcmp(name, VAUDIO_INTERFACE_VERSION) ? new (std::nothrow) CMadAudio : nullptr;
    if (status) *status = audio ? 0 : 1;
    return audio;
}
