#include "VRName.h"
#include <vector>
#include <sstream>
#include <map>
#include <list>
#include <iostream>
#include "VRMutex.h"
#include "toString.h"
#include "VRStorage_template.h"
#include "VRFunction.h"
#include "core/utils/system/VRSystem.h"

using namespace OSG;

namespace {
    VRMutex& nameRegistryMutex() {
        // Static VRName instances may unregister after the registry is destroyed.
        static auto* mutex = new VRMutex;
        return *mutex;
    }

    bool namespacesValid = true;
}

struct VRNamePool {
    list<pair<int,int>> ranges; // ranges of suffixes

    VRNamePool() {
        ranges.push_back(make_pair(-1,-1));
    }

    void mergeTest(list<pair<int,int>>::iterator& itr1) {
        auto itr2 = itr1; itr2++;
        if (itr2 == ranges.end()) return;
        if (itr2->first == itr1->second) { // overlap
            itr1->second = itr2->second;
            ranges.erase(itr2);
            return;
        }
        if (itr2->first == itr1->second+1) { // continuity
            itr1->second = itr2->second;
            ranges.erase(itr2);
            return;
        }
    }

    int get() {
        auto itr1 = ranges.begin();
        int res = itr1->second+1;
        itr1->second = res;
        mergeTest(itr1);
        return res;
    }

    void add(int i) {
        if (i < 0) return;

        for (auto itr = ranges.begin(); itr != ranges.end(); itr++) {
            int a = itr->first;
            int b = itr->second;
            if (i >= a && i <= b) return;  // already present
            if (i < a - 1) { ranges.insert(itr, make_pair(i, i)); return; } // insert as new range before current range
            if (i == a - 1) { itr->first = i; mergeTest(itr); return; } // extend current range at beginning
            if (i == b + 1) { itr->second = i; mergeTest(itr); return; } // extend range at end
        }

        ranges.push_back(make_pair(i, i)); // append new range
    }

    void sub(int i) {
        if (i < 0) return;

        for (auto itr = ranges.begin(); itr != ranges.end(); itr++) {
            if (i < itr->first) return;
            if (itr->first <= i && itr->second >= i) {
                if (itr->first == itr->second) { ranges.erase(itr); return; }
                if (itr->first == i) { itr->first++; return; }
                if (itr->second == i) { itr->second--; return; }
                auto np = make_pair(i+1, itr->second);
                itr->second = i-1;
                ranges.insert(++itr, np);
                return;
            }
        }
    }

    bool has(int i) {
        for (auto& range : ranges) {
            if (range.first <= i && range.second >= i) return true;
        }
        return false;
    }
};

VRNameSpace::VRNameSpace(string nspace) : nspace(nspace) {}

int VRNameSpace::getSuffix(const string& base, const int& hint) {
    VRLock lock(nameRegistryMutex());
    auto& pool = nameDict[base];
    if (hint != -1 && !pool.has(hint)) return hint;
    return pool.get();
}

void VRNameSpace::removeName(const string& base, const int& suffix) {
    VRLock lock(nameRegistryMutex());
    if (nameDict.count(base)) nameDict[base].sub(suffix);
}

string VRNameSpace::compileName(const string& base, const int& suffix) {
    VRLock lock(nameRegistryMutex());
    if (!unique) return base;
    string name = base;
    if (suffix > 0) name += separator + toString(suffix);
    nameDict[base].add(suffix);
    return name;
}

void VRNameSpace::setSeparator(char s) {
    VRLock lock(nameRegistryMutex());
    separator = s;
}

void VRNameSpace::setUniqueNames(bool b) {
    VRLock lock(nameRegistryMutex());
    unique = b;
}

void VRNameSpace::filterNameChars(string chars, char replacement) {
    VRLock lock(nameRegistryMutex());
    filter = chars;
    filter_rep = replacement;
}

void VRNameSpace::applyFilter(string& name) {
    VRLock lock(nameRegistryMutex());
    for (char c : filter) replace(name.begin(), name.end(),c,filter_rep);
}

int VRNameSpace::getNameNumber() {
    VRLock lock(nameRegistryMutex());
    int N = 0;
    for (const auto& n : nameDict) {
        for (const auto& r : n.second.ranges) {
            int first = max(0, r.first);
            if (r.second >= first) N += r.second - first + 1;
        }
    }
    return N;
}

void VRNameSpace::print() {
    VRLock lock(nameRegistryMutex());
    for (auto n : nameDict) {
        cout << "\n " << n.first << flush;
        for (auto r : n.second.ranges) cout << "\n  " << r.first << " " << r.second << flush;
    }
}

class VRNameManager {
    private:
        map<string, VRNameSpace> nameDicts;

    public:
        VRNameManager() {}
        ~VRNameManager() {
            VRLock lock(nameRegistryMutex());
            namespacesValid = false;
        }

        VRNameSpace* getNameSpace(string s) {
            if (!nameDicts.count(s)) nameDicts[s] = VRNameSpace(s);
            return &nameDicts[s];
        }

        void print() {
            for (auto& ns : nameDicts) ns.second.print();
        }
};

VRNameManager nmgr;

VRName::VRName() {
    store("name_suffix", &name_suffix);
    store("base_name", &base_name);
    store("name_space", &nameSpaceName);

    regStorageSetupFkt(VRStorageCb::create("name_update", bind(&VRName::setup, dynamic_cast<VRName*>(this), placeholders::_1)));
}

VRName::~VRName() { doUnregister(); }

void VRName::printInternals() {
    VRLock lock(nameRegistryMutex());
    if (namespacesValid) nmgr.print();
}
VRNameSpace* VRName::getNameSpace() { return nameSpace; }
VRNameSpace* VRName::resetNameSpace() { return setNameSpace("__global__"); }
string VRName::getName() { return name; }
string VRName::getBaseName() { return base_name; }
int VRName::getNameSuffix() { return name_suffix; }

void VRName::doRegister() {
    VRLock lock(nameRegistryMutex());
    if (!namespacesValid) return;
    doUnregister();
    if (!nameSpace) nameSpace = nmgr.getNameSpace(nameSpaceName);
    if (base_name == "") { name = "";  return; }
    name = nameSpace->compileName(base_name, name_suffix);
    if (nameSpace->unique) {
        registeredBaseName = base_name;
        registeredSuffix = name_suffix;
        registeredNameSpace = nameSpace;
    }
}

void VRName::doUnregister() {
    VRLock lock(nameRegistryMutex());
    if (!namespacesValid) return;
    if (!registeredNameSpace) return;
    registeredNameSpace->removeName(registeredBaseName, registeredSuffix);
    registeredNameSpace = 0;
}

VRNameSpace* VRName::setNameSpace(string s) {
    VRLock lock(nameRegistryMutex());
    if (!namespacesValid) return 0;
    nameSpaceName = s;
    if (nameSpace && nameSpace->nspace == s) return nameSpace;
    doUnregister();
    nameSpace = nmgr.getNameSpace(s);
    if (nameSpace->unique && !base_name.empty()) name_suffix = nameSpace->getSuffix(base_name, name_suffix);
    doRegister();
    return nameSpace;
}

string VRName::setName(string name) {
    VRLock lock(nameRegistryMutex());
    if (!namespacesValid) return "";
    if (!nameSpace) nameSpace = nmgr.getNameSpace(nameSpaceName);
    nameSpace->applyFilter(name);
    if (this->name == name) return this->name; // already named like that, return

    doUnregister();
    base_name = name;
    name_suffix = 0;

    if (nameSpace->unique && !name.empty()) {
        int hint = -1;

        // check if passed name has a base|separator|suffix structure
        auto vs = splitString(name, nameSpace->separator);
        if (vs.size() > 1) {
            string last = *vs.rbegin();
            bool isNumber = !last.empty() && (last.find_first_not_of( "0123456789" ) == string::npos);
            if (isNumber) {
                hint = toInt(last);
                base_name = vs[0];
                for (unsigned int i=1; i<vs.size()-1; i++) base_name += nameSpace->separator + vs[i];
            }
        }

        name_suffix = nameSpace->getSuffix(base_name, hint);
    }

    doRegister();
    return this->name;
}

void VRName::setup(VRStorageContextPtr context) {
    VRLock lock(nameRegistryMutex());
    if (!namespacesValid) return;
    doUnregister();
    nameSpace = nmgr.getNameSpace(nameSpaceName);
    bool expectUnique = context ? context->checkUniqueNaming : 1;
    if (expectUnique && nameSpace->unique && !base_name.empty()) name_suffix = nameSpace->getSuffix(base_name, name_suffix);
    doRegister();
}

