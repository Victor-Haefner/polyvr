#include "VRTimer.h"
#include "core/utils/system/VRSystem.h"
#include <iostream>

#ifdef _WIN32
#include <minmax.h>
#endif

using namespace std;
using namespace OSG;

VRTimer::VRTimer() { start(); }
VRTimerPtr VRTimer::create() { return VRTimerPtr(new VRTimer()); }

void VRTimer::start() { single.start = getTime()*1e-3; }
double VRTimer::stop() { double t = getTime()*1e-3; return max(0.0, t - single.start); }

void VRTimer::reset() {
    start();
    timers.clear();
}

map<string, VRTimer::timer> VRTimer::beacons = map<string, VRTimer::timer>();

void VRTimer::start(string t) {
    if (timers.count(t) == 0) timers[t] = timer();
    timers[t].start = getTime()*1e-3;
}

double VRTimer::stop(string t) {
    timers[t].total += getTime()*1e-3 - timers[t].start;
    return timers[t].total;
}

double VRTimer::get(std::string t) { return timers[t].total; }

double VRTimer::toggle(std::string t1, std::string t2) {
    double T = stop(t1);
    start(t2);
    return T;
}

void VRTimer::print() {
    cout << "\nProfiling results:";
    map<string, timer>::iterator itr;
    for(itr = timers.begin(); itr != timers.end(); itr++) cout << "\n  " << itr->first << " : " << itr->second.total << flush;
    cout << endl << endl;
    timers.clear();
}

void VRTimer::emitBeacon(string b) {
    if (!beacons.count(b)) beacons[b] = timer();
    else {
        int t = getTime()*1e-3;
        cout << "time beacon " << b << ": " << t - beacons[b].start << endl;
        beacons[b].start = t;
    }
}

double VRTimer::getBeacon(string b) {
    if (!beacons.count(b)) beacons[b] = timer();
    double t = getTime()*1e-3;
    double res = t - beacons[b].start;
    beacons[b].start = t;
    return res;
}
