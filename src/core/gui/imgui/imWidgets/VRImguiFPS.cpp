#include "VRImguiFPS.h"
#include <algorithm>
#include <cstdio>

ImguiFPS::ImguiFPS() {}

void ImguiFPS::update(const float& fps) {
    int second = int(ImGui::GetTime());
    if (second != lastFpsSecond) {
        lastFpsSecond = second;
        append(fps);
    }
}

void ImguiFPS::append(const float& fps) {
    currentFPS = fps;
    if (count < int(history.size())) count++;
    history[nextSlot] = fps;
    nextSlot = (nextSlot+1)%history.size();
}

float ImguiFPS::width() {
    return 110 * ImGui::GetIO().FontGlobalScale;
}

bool ImguiFPS::render() {
    ImGui::Dummy(ImVec2(width(), ImGui::GetFrameHeight()));
    if (!ImGui::IsItemVisible()) return false;

    auto drawBG = [&](const ImVec2& a, const ImVec2& b) {
        auto draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(a, b, ImGui::GetColorU32(ImGuiCol_FrameBg), ImGui::GetStyle().FrameRounding);
    };

    auto drawLabel = [&](const ImVec2& a, const ImVec2& b) {
        char label[32];
        snprintf(label, sizeof(label), "%.0f FPS", currentFPS);
        ImVec2 size = ImGui::CalcTextSize(label);
        ImVec2 pos((a.x + b.x - size.x) * 0.5f, (a.y + b.y - size.y) * 0.5f);
        auto draw = ImGui::GetWindowDrawList();
        draw->AddText(pos, ImGui::GetColorU32(ImGuiCol_Text), label);
    };

    auto drawCurve = [&](const ImVec2& a, const ImVec2& b) {
        float low = currentFPS, high = currentFPS, sum = 0;
        for (int i = 0; i < count; i++) {
            low = min(low, history[i]);
            high = max(high, history[i]);
            sum += history[i];
        }

        // Keep the newest sample at the right edge while the history fills.
        int n = history.size();
        float dx = (b.x - a.x - 4) / (n - 1);
        float dy = (b.y - a.y - 4) / max(60.f, high);
        if (count > 1) {
            auto draw = ImGui::GetWindowDrawList();
            for (int i = n - count; i < n; i++) {
                float fps = history[(nextSlot + i) % n];
                draw->PathLineTo(ImVec2(a.x + 2 + i * dx, b.y - 2 - fps * dy));
            }
            draw->PathStroke(ImGui::GetColorU32(ImGuiCol_PlotLines, 0.65f), 0, 1.5f);
        }
    };

    ImVec2 a = ImGui::GetItemRectMin();
    ImVec2 b = ImGui::GetItemRectMax();
    drawBG(a,b);
    if (count > 0) {
        drawCurve(a,b);
        drawLabel(a,b);
    }
    return true;
}
