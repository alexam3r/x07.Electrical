#pragma once

#include <cstddef>
#include <cstdint>

namespace electrical {

enum class CommandAction : uint8_t {
    None = 0,
    SetFlat7Energy,
    SetFlat8Energy,
    Restart,
    Invalid
};

struct CommandResult {
    CommandAction action   = CommandAction::None;
    uint64_t      milliKwh = 0ULL;
};

class CommandRouter {
public:
    explicit CommandRouter(const char* baseTopic);

    CommandResult route(const char* topic, const uint8_t* payload, size_t length) const;
    static bool parseMilliKwh(const uint8_t* payload, size_t length, uint64_t& outMilliKwh);

private:
    const char* baseTopic_;
    size_t      baseLen_;
};

}  // namespace electrical
