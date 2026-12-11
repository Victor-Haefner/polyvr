#ifndef VRPROPERTY_H_INCLUDED
#define VRPROPERTY_H_INCLUDED

#include "VROntologyUtils.h"
#include "addons/Semantics/VRSemanticsFwd.h"
#include "core/utils/VRName.h"
#include "core/utils/VRFunctionFwd.h"
#include <OpenSG/OSGConfig.h>

using namespace std;
OSG_BEGIN_NAMESPACE;

class VRProperty : public VROntoID, public VRName {
    private:
        string type;
        string value;
        vector<string> parents;
        VRMessageCbPtr onChangeCb;

    public:
        VRProperty(string name, string type = "");
        static VRPropertyPtr create(string name = "none", string type = "");
        VRPropertyPtr copy();
        VRPropertyPtr clone();

        void setType(string type);
        void setValue(string value);
        void setParents(const vector<string>& value);
        void addParent(string parent);
        string getType();
        string getValue();
        vector<string> getParents();

        void onChange(VRMessageCbPtr cb);

        string toString();
};

OSG_END_NAMESPACE;

#endif
