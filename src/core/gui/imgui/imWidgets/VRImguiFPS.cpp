#include "VRImguiFPS.h"

ImguiFPS::ImguiFPS() {}

void ImguiFPS::append(float fps) {
    currentFPS = fps;
    history[nextSlot] = fps;
    nextSlot = (nextSlot+1)%history.size();
}

bool ImguiFPS::render() {
    return true;
}
