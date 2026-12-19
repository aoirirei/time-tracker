#pragma once
#include "TimeValidation.h"

namespace time_tracker {
inline void validRange(const std::string& start,const std::string& end,const std::string& now) {
    const auto a=timestampMicros(start), b=timestampMicros(end);
    if (b<=a) throw ApiError(drogon::k400BadRequest,"ended_at must be later than started_at");
    if (b>timestampMicros(now)) throw ApiError(drogon::k400BadRequest,"Manual entries must not be in the future");
}

inline void validateStart(bool resume, bool isPaused, bool completed, bool hasActive) {
    if (completed) throw ApiError(drogon::k409Conflict, "Task is completed");
    if (hasActive) throw ApiError(drogon::k409Conflict, "User already has an active timer");
    if (resume != isPaused)
        throw ApiError(drogon::k409Conflict, isPaused ? "Use resume for a paused task" : "Task is not paused");
}
}
