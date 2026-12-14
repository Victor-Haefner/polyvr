#ifndef VRIMGUIFPS_H_INCLUDED
#define VRIMGUIFPS_H_INCLUDED

#include <imgui.h>
#include <string>
#include <array>

using namespace std;

class ImguiFPS {
	private:
	    array<float, 60> history = {};
        int count = 0;
        int nextSlot = 0;
        double currentFPS = 0;
        int lastFpsSecond = 0;

	public:
		ImguiFPS();

        static float width();
        bool render();
        void append(const float& fps);
        void update(const float& fps);
};

#endif //VRIMGUIFPS_H_INCLUDED
