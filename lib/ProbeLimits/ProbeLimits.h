#pragma once

struct ProbeLimits {
    float target, minimum;
};

ProbeLimits adjust_probe_limits(float target, float minimum, bool target_given, bool minimum_given);
