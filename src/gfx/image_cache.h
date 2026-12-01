// (0.91.x, the plan after 0.90.0, Step 2) A cache of pictures made once and drawn many times (the card designs), sized for a PC:
// when it is full, the pictures not drawn for longest go - never one asked for in this frame, since its caller may still be
// holding it. The app counts the frames (nextFrame). Main thread only.
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

#include "gfx/image.h"

namespace imgcache {

uint64_t frame();      // the frame being drawn
void nextFrame();      // the app, before each frame it draws

class Cache {
public:
    explicit Cache(size_t limitBytes) : limit_(limitBytes) {}
    // the picture kept under this key (marked as drawn now), or null
    const Image* find(const std::string& key);
    // keeps it (making room first) and returns where it is now
    const Image* put(const std::string& key, Image&& img);
    void setLimit(size_t bytes) { limit_ = bytes; }
    size_t bytes() const { return bytes_; }
    size_t count() const { return m_.size(); }

private:
    struct Entry {
        Image img;
        uint64_t used = 0;
    };
    void makeRoom(size_t more);
    std::map<std::string, Entry> m_;
    size_t limit_, bytes_ = 0;
};

}  // namespace imgcache
