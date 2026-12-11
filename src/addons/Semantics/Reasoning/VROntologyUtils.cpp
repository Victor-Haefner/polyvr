#include "VROntologyUtils.h"
#include <atomic>

int guid() {
    static std::atomic<int> id{0};
    return ++id;
}

VROntoID::VROntoID() { ID = guid(); }
