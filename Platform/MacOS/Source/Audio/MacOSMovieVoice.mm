#include "MacOSMovieVoice.h"
#include "AVAudioBridge.h"

#define Byte AppleByte
#import <AVFoundation/AVFoundation.h>
#undef Byte

#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <vector>

namespace
{
constexpr uint32_t ChannelCount = 2;
constexpr float SampleScale = 1.0f / 32768.0f;

struct MovieAudioRing
{
    std::array<short, OpenALMovieVoice::CapacityFrames * ChannelCount> samples{};
    std::mutex renderMutex;
    std::atomic<uint64_t> written{0};
    std::atomic<uint64_t> consumed{0};
    std::atomic<float> gain{0.0f};
    std::atomic<bool> isPlaying{false};
    std::atomic<bool> isEnded{false};

    uint32_t queuedFrames() const
    {
        return static_cast<uint32_t>(written.load(std::memory_order_acquire) - consumed.load(std::memory_order_acquire));
    }

    static size_t sampleIndex(uint64_t frame)
    {
        return static_cast<size_t>(frame % OpenALMovieVoice::CapacityFrames) * ChannelCount;
    }

    void append(const short* pcm, uint32_t frames)
    {
        const uint64_t first = written.load(std::memory_order_relaxed);
        for (uint32_t frame = 0; frame < frames; ++frame)
        {
            std::copy_n(pcm + static_cast<size_t>(frame) * ChannelCount, ChannelCount, &samples[sampleIndex(first + frame)]);
        }
        written.store(first + frames, std::memory_order_release);
    }

    uint32_t render(float* left, float* right, uint32_t frames)
    {
        const std::unique_lock<std::mutex> lock(renderMutex, std::try_to_lock);
        if (!lock.owns_lock() || !isPlaying.load(std::memory_order_acquire))
        {
            return 0;
        }

        const uint64_t first = consumed.load(std::memory_order_relaxed);
        const uint32_t count = std::min(frames, queuedFrames());
        const float scale = gain.load(std::memory_order_relaxed) * SampleScale;
        for (uint32_t frame = 0; frame < count; ++frame)
        {
            const short* sample = &samples[sampleIndex(first + frame)];
            left[frame] = sample[0] * scale;
            right[frame] = sample[1] * scale;
        }
        consumed.store(first + count, std::memory_order_release);
        return count;
    }

    void clear()
    {
        const std::lock_guard<std::mutex> lock(renderMutex);
        isPlaying = false;
        isEnded = false;
        written = 0;
        consumed = 0;
    }
};

AVAudioSourceNode* CreateSourceNode(const std::shared_ptr<MovieAudioRing>& ring, AVAudioFormat* format)
{
    const std::shared_ptr<MovieAudioRing> source = ring;
    return [[AVAudioSourceNode alloc] initWithFormat:format
                                         renderBlock:^OSStatus(BOOL* isSilence, const AudioTimeStamp*, AVAudioFrameCount frames, AudioBufferList* output) {
        float* left = static_cast<float*>(output->mBuffers[0].mData);
        float* right = static_cast<float*>(output->mBuffers[1].mData);
        const uint32_t rendered = source->render(left, right, frames);
        std::fill(left + rendered, left + frames, 0.0f);
        std::fill(right + rendered, right + frames, 0.0f);
        *isSilence = rendered == 0;
        return noErr;
    }];
}
}

struct OpenALMovieVoice::Channel
{
    std::shared_ptr<MovieAudioRing> ring;
    AVAudioSourceNode* node;
    int sampleRate;

    static std::vector<std::shared_ptr<Channel>>& idle()
    {
        static std::vector<std::shared_ptr<Channel>> channels;
        return channels;
    }
};

std::shared_ptr<OpenALMovieVoice::Channel> OpenALMovieVoice::acquireChannel()
{
    AVAudioEngine* engine = (__bridge AVAudioEngine*)avbridge_get_engine();
    AVAudioMixerNode* mixer = (__bridge AVAudioMixerNode*)avbridge_get_mixer2D();
    if (!engine || !mixer)
    {
        return nullptr;
    }

    std::vector<std::shared_ptr<Channel>>& idle = Channel::idle();
    while (!idle.empty())
    {
        const std::shared_ptr<Channel> channel = idle.back();
        idle.pop_back();
        if (channel->node.engine == engine)
        {
            return channel;
        }
    }

    const double sampleRate = [mixer outputFormatForBus:0].sampleRate;
    AVAudioFormat* format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:sampleRate channels:ChannelCount];
    if (sampleRate <= 0.0 || !format)
    {
        return nullptr;
    }

    const auto ring = std::make_shared<MovieAudioRing>();
    AVAudioSourceNode* node = CreateSourceNode(ring, format);
    [engine attachNode:node];
    [engine connect:node to:mixer format:format];
    return std::make_shared<Channel>(Channel{ring, node, static_cast<int>(sampleRate)});
}

std::shared_ptr<OpenALMovieVoice> OpenALMovieVoice::create()
{
    std::shared_ptr<Channel> channel = acquireChannel();
    if (!channel)
    {
        return nullptr;
    }
    return std::shared_ptr<OpenALMovieVoice>(new OpenALMovieVoice(std::move(channel)));
}

OpenALMovieVoice::OpenALMovieVoice(std::shared_ptr<Channel> channel)
    : m_channel(std::move(channel))
{
}

OpenALMovieVoice::~OpenALMovieVoice()
{
    close();
}

void OpenALMovieVoice::update()
{
    if (m_channel && !connected())
    {
        avbridge_restart_if_stopped();
    }
}

bool OpenALMovieVoice::connected() const
{
    return m_channel && m_channel->node.engine.isRunning;
}

uint64_t OpenALMovieVoice::recoveryEpoch() const
{
    return 0;
}

bool OpenALMovieVoice::queue(const short* pcm, uint32_t frames)
{
    if (!m_channel || m_channel->ring->isEnded || frames == 0 || frames > availableFrames())
    {
        return false;
    }

    m_channel->ring->append(pcm, frames);
    return true;
}

uint32_t OpenALMovieVoice::availableFrames() const
{
    return m_channel ? CapacityFrames - m_channel->ring->queuedFrames() : 0;
}

uint64_t OpenALMovieVoice::readFrames()
{
    return m_channel ? m_channel->ring->consumed.load(std::memory_order_acquire) : 0;
}

int OpenALMovieVoice::sampleRate() const
{
    return m_channel ? m_channel->sampleRate : 0;
}

bool OpenALMovieVoice::play()
{
    if (!m_channel)
    {
        return false;
    }

    m_channel->ring->isPlaying = true;
    return true;
}

bool OpenALMovieVoice::pause()
{
    if (!m_channel)
    {
        return false;
    }

    m_channel->ring->isPlaying = false;
    return true;
}

bool OpenALMovieVoice::end()
{
    if (!m_channel)
    {
        return false;
    }

    m_channel->ring->isEnded = true;
    return true;
}

bool OpenALMovieVoice::finished() const
{
    return m_channel && m_channel->ring->isEnded && m_channel->ring->queuedFrames() == 0;
}

bool OpenALMovieVoice::failed() const
{
    return !m_channel;
}

bool OpenALMovieVoice::setGain(float gain)
{
    if (!m_channel)
    {
        return false;
    }

    m_channel->ring->gain = gain;
    return true;
}

bool OpenALMovieVoice::reset()
{
    if (!m_channel)
    {
        return false;
    }

    m_channel->ring->clear();
    return true;
}

void OpenALMovieVoice::close()
{
    if (!m_channel)
    {
        return;
    }

    m_channel->ring->clear();
    Channel::idle().push_back(std::move(m_channel));
}
