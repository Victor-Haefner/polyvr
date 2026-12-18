#ifndef VRENTITY_H_INCLUDED
#define VRENTITY_H_INCLUDED

#include <iterator>
#include "core/math/OSGMathFwd.h"
#include "VROntologyUtils.h"
#include "VRProperty.h"
#include "core/utils/VRName.h"
#include "core/utils/toString.h"

using namespace std;
OSG_BEGIN_NAMESPACE;

struct VRPropertyValue {// allows to cast type in py bindings
    VRPropertyPtr p;
    VROntologyPtr o;
    VRPropertyValue(VRPropertyPtr p, VROntologyPtr o) : p(p), o(o) {}
    VRPropertyValue() {}
};

class VREntity : public std::enable_shared_from_this<VREntity>, public VROntoID, public VRName {
    private:
        vector<VRConceptWeakPtr> concepts;
        vector<string> conceptNames;
        map<string, map<int, VRPropertyPtr> > properties;
        VROntologyWeakPtr ontology;
        VRObjectWeakPtr sgObject;

    public:
        VREntity(string name, VROntologyPtr o, VRConceptPtr c = 0);
        VREntity();

        static VREntityPtr create(string name = "none", VROntologyPtr o = 0, VRConceptPtr c = 0);
        VREntityPtr ptr();
        VREntityPtr copy();

        VROntologyPtr getOntology();

        void addConcept(VRConceptPtr c);
        VRConceptPtr getConcept();
        vector<VRConceptPtr> getConcepts();
        vector<string> getConceptNames();
        bool hasProperty(string p);
        VRPropertyPtr getConceptProperty(string p, bool warn = true);
        vector<VRPropertyPtr> getConceptProperties();
        void rem(VRPropertyPtr);
        string getConceptList();
        map<string, map<int, VRPropertyPtr> > getProperties();

        void syncSimulationProperties(const VREntity& source);

        void setSGObject(VRObjectPtr o);
        VRObjectPtr getSGObject();

        void addProperty(VRPropertyPtr prop, string name, string value, int pos = 0);
        void set(string prop, string value, int pos = 0);
        void add(string prop, string value);
        void clear(string prop);
        void setVector(string prop, vector<string> value, string type, int pos = 0);
        void addVector(string prop, vector<string> value, string type);
        void setVec3(string prop, Vec3d value, string type, int pos = 0);
        void addVec3(string prop, Vec3d value, string type);
        string asVectorString();

        VRPropertyPtr get(const string& prop, int i = 0);
        vector<VRPropertyPtr> getAll(string prop = "");
        vector<VRPropertyPtr> getVector(const string& prop, int i = 0);
        vector< vector<VRPropertyPtr> > getAllVector(const string& prop);

        VRPropertyValue getStringValue(string prop, int i = 0);
        vector<VRPropertyValue> getAllStringValues(string prop = "");
        vector<VRPropertyValue> getStringVector(string prop, int i = 0);
        vector< vector<VRPropertyValue> > getAllStringVector(string prop);

        template<class T> T getValue(const string& prop, T t, int i = 0) {
            auto P = get(prop, i);
            if (P) toValue(P->getValue(), t);
            else set(prop, ::toString(t));
            return t;
        }

        template<class T> T readValue(const string& prop, T fallback, int i = 0) const {
            auto property = properties.find(prop);
            if (property == properties.end()) return fallback;
            const auto& values = property->second;
            const int count = values.size();
            if (i < 0) i += count;
            if (i >= 0 && i < count) {
                const auto& value = std::next(values.begin(), i)->second;
                if (value) toValue(value->getValue(), fallback);
            }
            return fallback;
        }

        template<class T> vector<T> getAllValues(const string& prop) {
            vector<T> v;
            for (auto p : getAll(prop)) {
                T t;
                toValue(p->getValue(), t);
                v.push_back(t);
            }
            return v;
        }

        VREntityPtr getEntity(const string& prop, int i = 0);
        vector<VREntityPtr> getAllEntities(const string& prop = "");
        Vec3d getVec3(const string& prop, int i = 0);
        vector< Vec3d > getAllVec3(const string& prop);

        bool is_a(string concept_);
        string toString();
        void save(XMLElementPtr e, int p) override;
        void load(XMLElementPtr e, VRStorageContextPtr context = 0) override;
};

OSG_END_NAMESPACE;

#endif
