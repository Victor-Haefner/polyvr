#ifndef VRIMGUIFPS_H_INCLUDED
#define VRIMGUIFPS_H_INCLUDED

#include <imgui.h>
#include <string>
#include <array>

using namespace std;

class ImguiFPS {
	private:
	    array<float, 60> history = {};
        int nextSlot = 0;
        double currentFPS = 0;

	public:
		ImguiFPS();

        bool render();
        void append(float fps);
};

#endif //VRIMGUIFPS_H_INCLUDED
