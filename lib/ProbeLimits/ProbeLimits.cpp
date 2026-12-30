#include "ProbeLimits.h"
#include <algorithm>

ProbeLimits adjust_probe_limits(float target, float minimum, bool target_given, bool minimum_given) {
    if(target_given == minimum_given) return {target, minimum};
    if(target_given) {
        if(target <= 0) minimum = 0;
        else if(target <= minimum) minimum = std::max(0.0f, target - 1);
    } else if(target > 0 && minimum >= target) {
        target = minimum + 1;
    }
    return {target, minimum};
}
