#ifndef RAW_VIDEO_GENERATOR_H
#define RAW_VIDEO_GENERATOR_H

#include <atomic>

class RawVideoSender;

class RawVideoGenerator
{
public:
    RawVideoGenerator(RawVideoSender &sender, std::atomic_bool &stopRequested);

    int run();

private:
    RawVideoSender &m_sender;
    std::atomic_bool &m_stopRequested;
};

#endif // RAW_VIDEO_GENERATOR_H
