#include "gfx/image_cache.h"

#include <algorithm>
#include <vector>

namespace imgcache {

namespace {
uint64_t& frameNo() {
    static uint64_t n = 1;
    return n;
}
}  // namespace

uint64_t frame() { return frameNo(); }
void nextFrame() { ++frameNo(); }

const Image* Cache::find(const std::string& key) {
    auto it = m_.find(key);
    if (it == m_.end()) return nullptr;
    it->second.used = frameNo();
    return &it->second.img;
}

void Cache::makeRoom(size_t more) {
    if (bytes_ + more <= limit_) return;
    std::vector<std::pair<uint64_t, const std::string*>> old;
    for (const auto& e : m_)
        if (e.second.used < frameNo()) old.push_back({e.second.used, &e.first});
    std::sort(old.begin(), old.end());
    const size_t target = limit_ / 4 * 3;
    std::vector<std::string> gone;
    size_t b = bytes_;
    for (const auto& o : old) {
        if (b + more <= target) break;
        b -= m_.find(*o.second)->second.img.px.size() * 4;
        gone.push_back(*o.second);
    }
    for (const std::string& k : gone) m_.erase(k);
    bytes_ = b;
}

const Image* Cache::put(const std::string& key, Image&& img) {
    auto it = m_.find(key);
    if (it != m_.end()) {
        bytes_ -= it->second.img.px.size() * 4;
        m_.erase(it);
    }
    const size_t more = img.px.size() * 4;
    makeRoom(more);
    Entry& e = m_[key];
    e.img = std::move(img);
    e.used = frameNo();
    bytes_ += more;
    return &e.img;
}

}  // namespace imgcache
