#pragma once

#include <cstdint>
#include <memory>

class OpenALMovieVoice
{
public:
    static constexpr uint32_t CapacityFrames = 16384;

    static std::shared_ptr<OpenALMovieVoice> create();

    ~OpenALMovieVoice();

    void update();
    bool connected() const;
    uint64_t recoveryEpoch() const;
    bool queue(const short* pcm, uint32_t frames);
    uint32_t availableFrames() const;
    uint64_t readFrames();
    int sampleRate() const;
    bool play();
    bool pause();
    bool end();
    bool finished() const;
    bool failed() const;
    bool setGain(float gain);
    bool reset();
    void close();

private:
    struct Channel;

    explicit OpenALMovieVoice(std::shared_ptr<Channel> channel);

    static std::shared_ptr<Channel> acquireChannel();

    std::shared_ptr<Channel> m_channel;
};
