#ifndef VRMUTEX_H_INCLUDED
#define VRMUTEX_H_INCLUDED

namespace OSG {

struct InnerMutex;

class VRMutex {
    private:
        InnerMutex* mutex = 0;

    public:
        VRMutex();
        ~VRMutex();

        InnerMutex* mtx();
};

class VRLock {
    private:
        InnerMutex* mutex = 0;
        bool locked = false;

    public:
        VRLock(VRMutex& m);
        VRLock(const VRLock&) = delete;
        VRLock& operator=(const VRLock&) = delete;
        ~VRLock();

        void lock();
        void unlock();
};

}

#endif // VRMUTEX_H_INCLUDED
