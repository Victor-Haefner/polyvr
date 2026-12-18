#include "VROntology.h"
#include "VRReasoner.h"
#include "VRProperty.h"
#ifndef WITHOUT_RAPTOR
#include "VROWLImport.h"
#endif
#include "VROWLExport.h"
#include "core/utils/toString.h"
#include "core/utils/VRStorage_template.h"
#include "core/utils/system/VRSystem.h"
#include "core/scene/VRScene.h"
#include "core/scene/VRSemanticManager.h"
#ifndef WITHOUT_IMGUI
#include "core/gui/VRGuiManager.h"
#include "core/gui/VRGuiConsole.h"
#endif
#include <algorithm>
#include <functional>
#include <iostream>

#ifndef WITHOUT_IMGUI
#define WARN(x) \
VRConsoleWidget::get( "Errors" )->write( x+"\n" );
#else
#define WARN(x) \
std::cout << x << std::endl;
#endif

using namespace OSG;

VROntology::VROntology(string name) {
    setStorageType("Ontology");
    setPersistency(0);
    setNameSpace("Ontology");
    setName(name);

    storeMap("Entities", &entities, true);
    storeMap("Rules", &rules, true);
    store("flag", &flag);
    regStorageSetupFkt( VRStorageCb::create("ontology setup", bind(&VROntology::setup, this, placeholders::_1)) );
}

VROntologyPtr VROntology::create(string name) {
    auto o = VROntologyPtr( new VROntology(name) );
    static VRConceptPtr thing = VRConcept::create("Thing", o);
    o->thing = thing;
    o->concepts["Thing"] = o->thing;
    o->storeObj("Thing", o->thing);
    auto f = o->addConcept("float");
    auto i = o->addConcept("int");
    auto s = o->addConcept("string");
    f->addProperty("var", "float");
    i->addProperty("var", "int");
    s->addProperty("var", "string");
    return o;
}

VROntologyPtr VROntology::ptr() { return shared_from_this(); }

void VROntology::setup(VRStorageContextPtr context) {
    //map<int, VRConceptPtr> cpts;
    //thing->getDescendance(cpts);
    //for (auto& c : cpts) concepts[c.second->getName()] = c.second;

    auto insts = entities;
    entities.clear();
    for (auto& i : insts) {
        auto entityConcepts = i.second->getConcepts();
        for (const auto& name : i.second->getConceptNames()) {
            auto entry = concepts.find(name);
            if (entry == concepts.end()) continue;
            auto c = entry->second.lock();
            if (c && find(entityConcepts.begin(), entityConcepts.end(), c) == entityConcepts.end()) {
                i.second->addConcept(c);
            }
        }
        entities[i.second->ID] = i.second; // update ID mapping
    }

    auto rls = rules;
    rules.clear();
    for (auto& r : rls) {
        rules[r.second->ID] = r.second; // update ID mapping
    }
}

VRConceptPtr VROntology::getConcept(string name) {
    /*cout << "add concept " << name << "in: ";
    for (auto c : concepts) if (auto p = c.second.lock()) cout << " " << c.first << " " << p->ID << " ";
    cout << endl;*/
    if (recentConcepts.count(name)) return recentConcepts[name];

    VRConceptPtr p;
    if (concepts.count(name)) p = concepts[name].lock();
    else {
        for (auto ow : dependencies) {
            if (auto o = ow.second.lock()) {
                p = o->getConcept(name);
                if (p) {
                    //p = p->copy();
                    addConcept(p);
                    break;
                }
            }
        }
    }
    //cout << "found " << p->name << " " << p->ID << endl;
    //if (!p) cout << "Warning: concept " << name << " not found in ontology " << getName() << endl;
    if (p) {
        if (recentConcepts.size() > 10) { // too big, remove random element
            auto it = recentConcepts.begin();
            advance(it, rand() % recentConcepts.size());
            recentConcepts.erase(it);
        }
        recentConcepts[name] = p;
    }
    return p;
}

VRPropertyPtr VROntology::getProperty(string prop) {
    if (properties.count(prop)) return properties[prop];
    return 0;
}

vector<VRConceptPtr> VROntology::getConcepts() {
    vector<VRConceptPtr> res;
    for (auto c : concepts) res.push_back(c.second.lock());
    return res;
}

VRConceptPtr VROntology::addConcept(string concept_, string parents, map<string, string> props, string comment) {
    if (concepts.count(concept_) && concept_ != "Thing") { cout << "WARNING in VROntology::addConcept, " << concept_ << " known, skipping!\n"; return 0;  }

    vector<VRConceptPtr> Parents;
    if (parents != "") {
        for (auto parent : splitString(parents, ' ')) {
            auto p = getConcept(parent);
            if (!p) { WARN("WARNING in VROntology::addConcept, " + parent + " not found while adding " + concept_); return 0;  }
            Parents.push_back(p);
        }
    }

    VRConceptPtr Concept;
    if (Parents.size() == 0) Concept = thing->append(concept_);
    else Concept = Parents[0]->append(concept_);

    //cout << "VROntology::addConcept " << concept << " " << parents << " " << Concept->getName() << " " << Concept->ID << endl;
    for (unsigned int i=1; i<Parents.size(); i++) Parents[i]->append(Concept);
    Concept->addAnnotation(comment, "comment");
    addConcept(Concept);
    for (auto p : props) Concept->addProperty(p.first, p.second);
    return Concept;
}

void VROntology::addConcept(VRConceptPtr c) {
    if (concepts.count(c->getName()) && c->getName() != "Thing") { WARN("WARNING in VROntology::addConcept, " + c->getName() + " known, skipping!"); return;  }
    if (c == thing) return;
    concepts[c->getName()] = c;
    if (!c->hasParent()) thing->append(c);
}

void VROntology::addProperty(VRPropertyPtr p) {
    if (properties.count(p->getName())) { WARN("WARNING in VROntology::addProperty, " + p->getName() + " known, skipping!"); return;  }
    properties[p->getName()] = p;
}

void VROntology::remConcept(VRConceptPtr c) {
    if (c == thing) return;
    if (!concepts.count(c->getName())) return;
    c->detach();
    concepts.erase(c->getName());
}

void VROntology::renameConcept(VRConceptPtr c, string newName) {
    if (c == thing) return;
    if (!concepts.count(c->getName())) return;
    concepts.erase(c->getName());
    c->setName(newName);
    addConcept(c);
}

void VROntology::remEntity(VREntityPtr e) {
    if (!e) return;
    if (!entities.count(e->ID)) return;
    entities.erase(e->ID);
}

void VROntology::remEntity(string name) {
    remEntity(getEntity(name));
}

void VROntology::remEntities(string concept_) {
    for (auto e : getEntities(concept_)) remEntity(e);
}

void VROntology::remRule(VROntologyRulePtr r) {
    if (!rules.count(r->ID)) return;
    rules.erase(r->ID);
}

void VROntology::renameEntity(VREntityPtr e, string s) {
    if (!entities.count(e->ID)) return;
    e->setName(s);
}

void VROntology::merge(VROntologyPtr o) { // Todo: check it well!
    for (auto c : o->rules) rules[c.first] = c.second;
    for (auto b : o->builtins) builtins[b.first] = b.second;
    for (auto c : o->concepts) {
        auto cn = c.second.lock();
        if (cn) concepts[cn->getName()] = cn;
    }
}

map<int, vector<VRConceptPtr>> VROntology::getChildrenMap() {
    map<int, vector<VRConceptPtr>> res;
    for (auto wc : concepts) {
        auto c = wc.second.lock();
        if (c) for (const auto& parent : c->getParents()) res[parent->getID()].push_back(c);
    }
    return res;
}

VROntologyPtr VROntology::copy() {
    auto o = create(name);
    o->merge(shared_from_this());
    return o;
}

VROntologyPtr VROntology::createSimulationSnapshot() const {
    auto snapshot = make_shared<VROntology>(name + " snapshot");

    auto cloneProperty = [](const VRPropertyPtr& source) {
        if (!source) return VRPropertyPtr();
        return source->clone();
    };

    map<const VRConcept*, VRConceptPtr> clonedConcepts;
    function<VRConceptPtr(const VRConceptPtr&)> cloneConcept = [&](const VRConceptPtr& source) -> VRConceptPtr {
        if (!source) return {};
        auto& conceptCopy = clonedConcepts[source.get()];
        if (conceptCopy) return conceptCopy;

        // Snapshot concepts are private to the snapshot and bypass the global concept registry.
        conceptCopy = make_shared<VRConcept>(source->getName(), snapshot);
        conceptCopy->ID = source->getID();
        snapshot->snapshotConcepts.push_back(conceptCopy);
        for (const auto& parent : source->getParents()) {
            if (auto clonedParent = cloneConcept(parent)) clonedParent->append(conceptCopy);
        }
        for (const auto& property : source->getLocalProperties()) {
            if (auto clone = cloneProperty(property)) conceptCopy->addProperty(clone);
        }
        for (const auto& annotation : source->getAnnotations()) {
            if (auto clone = cloneProperty(annotation)) conceptCopy->addAnnotation(clone);
        }
        return conceptCopy;
    };

    snapshot->thing = cloneConcept(thing);
    for (const auto& conceptEntry : concepts) snapshot->concepts[conceptEntry.first] = cloneConcept(conceptEntry.second.lock());
    for (const auto& property : properties) snapshot->properties[property.first] = cloneProperty(property.second);

    for (const auto& entry : entities) {
        const auto& source = entry.second;
        auto entity = VREntity::create(source->getName(), snapshot);
        entity->ID = source->ID;
        for (const auto& c : source->getConcepts()) entity->addConcept(cloneConcept(c));
        for (const auto& property : source->getProperties()) {
            if (property.second.empty()) entity->clear(property.first);
            for (const auto& value : property.second) {
                auto clone = cloneProperty(value.second);
                entity->addProperty(clone, property.first, clone ? clone->getValue() : string(), value.first);
            }
        }
        snapshot->addEntity(entity);
        snapshot->entitiesByName[source->getName()] = entity;
    }

    // Existing references are stored as names, including aliases in the source index.
    for (const auto& alias : entitiesByName) {
        if (!alias.second) continue;
        if (auto entity = snapshot->getEntity(alias.second->ID)) snapshot->entitiesByName[alias.first] = entity;
    }
    return snapshot;
}

VROntologyPtr VROntology::refreshSimulationSnapshot(VROntologyPtr snapshot) const {
    // Only reuse a private simulation snapshot with the same schema and name bindings.
    if (!snapshot || snapshot.get() == this || snapshot->snapshotConcepts.empty()
        || entities.size() != snapshot->entities.size() || concepts.size() != snapshot->concepts.size()
        || concepts.size() != snapshot->snapshotConcepts.size()
        || !properties.empty() || !snapshot->properties.empty()) return createSimulationSnapshot();

    auto sameConcepts = [](const vector<VRConceptPtr>& a, const vector<VRConceptPtr>& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) if (a[i]->ID != b[i]->ID) return false;
        return true;
    };
    auto sameProperties = [](const vector<VRPropertyPtr>& a, const vector<VRPropertyPtr>& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) {
            if (a[i]->ID != b[i]->ID || a[i]->getBaseName() != b[i]->getBaseName()
                || a[i]->getType() != b[i]->getType() || a[i]->getValue() != b[i]->getValue()
                || a[i]->getParents() != b[i]->getParents()) return false;
        }
        return true;
    };
    for (const auto& entry : concepts) {
        auto src = entry.second.lock();
        auto it = snapshot->concepts.find(entry.first);
        if (!src || it == snapshot->concepts.end()) return createSimulationSnapshot();
        auto dst = it->second.lock();
        if (!dst || src->ID != dst->ID || src->getName() != dst->getName()
            || !sameConcepts(src->getParents(), dst->getParents())
            || !sameProperties(src->getLocalProperties(), dst->getLocalProperties())
            || !sameProperties(src->getAnnotations(), dst->getAnnotations())) return createSimulationSnapshot();
    }
    // Match createSimulationSnapshot(): ignore stale aliases left by remEntity().
    size_t names = 0;
    for (const auto& alias : entitiesByName) {
        if (!alias.second || !entities.count(alias.second->ID)) continue;
        auto dst = snapshot->entitiesByName.find(alias.first);
        if (dst == snapshot->entitiesByName.end() || dst->second->ID != alias.second->ID)
            return createSimulationSnapshot();
        ++names;
    }
    auto target = snapshot->entities.begin();
    for (const auto& entry : entities) {
        const auto& src = entry.second;
        const auto& dst = target->second;
        if (entry.first != target->first || src->ID != dst->ID || src->getName() != dst->getName()
            || !sameConcepts(src->getConcepts(), dst->getConcepts())) return createSimulationSnapshot();
        if (!entitiesByName.count(src->getName())) ++names;
        ++target;
    }
    if (names != snapshot->entitiesByName.size()) return createSimulationSnapshot();

    target = snapshot->entities.begin();
    for (const auto& entry : entities) {
        target->second->syncSimulationProperties(*entry.second);
        ++target;
    }
    return snapshot;
}

vector<VROntologyRulePtr> VROntology::getRules() {
    vector<VROntologyRulePtr> res;
    for (auto r : rules) res.push_back(r.second);
    return res;
}

VRCallbackStrWrapperPtr VROntology::getBuiltin(const string& name) const {
    auto builtin = builtins.find(name);
    return builtin == builtins.end() ? nullptr : builtin->second;
}

VROntologyRulePtr VROntology::addRule(string rule, string ac) {
    for (auto r : rules) if (r.second->rule == rule) return r.second;
    VROntologyRulePtr r = VROntologyRule::create(rule, ac);
    rules[r->ID] = r;
    return r;
}

VREntityPtr VROntology::addVectorEntity(string name, string concept_, string x, string y, string z) {
    vector<string> v;
    v.push_back(x); v.push_back(y); v.push_back(z);
    return addVectorEntity(name, concept_, v);
}

VREntityPtr VROntology::addVectorEntity(string name, string concept_, vector<string> val) {
    auto i = addEntity(name, concept_);
    int N = val.size();
    if (0 < N) i->set("x", val[0]);
    if (1 < N) i->set("y", val[1]);
    if (2 < N) i->set("z", val[2]);
    if (3 < N) i->set("w", val[3]);
    return i;
}

void VROntology::addEntity(VREntityPtr& e) {
    if (!e) return;
    //pair<int, VREntityPtr> p1(e->ID,0);
    //auto p2 = entities.insert(p1);
    //p2.first->second = e;
    entities[e->ID] = e;
    entitiesByName[e->getName()] = e;

    //cout << "VROntology::addEntity " << entities.size() << " " << entities[e->ID] << endl;
}

VREntityPtr VROntology::addEntity(string name, string concept_, map<string, string> props) {
    auto c = getConcept(concept_);
    auto e = VREntity::create(name, ptr(), c);
    addEntity(e);
    for (auto p : props) e->set(p.first, p.second);
    /*int ID = guid();
    auto p = entities.emplace(ID, name, ptr(), c);
    VREntityPtr e = p.first->second;
    e->ID = ID;*/
    return e;
}

VREntityPtr VROntology::getEntity(int ID) {
    if (!entities.count(ID)) return 0;
    return entities[ID];
}

VREntityPtr VROntology::getEntity(string e) {
    if (!entitiesByName.count(e)) return 0;
    return entitiesByName[e];
}

vector<VREntityPtr> VROntology::getEntities(string concept_) {
    vector<VREntityPtr> res;
    if (concept_ != "") {
        for (auto i : entities) if (i.second->is_a(concept_)) res.push_back(i.second);
    } else for (auto i : entities) res.push_back(i.second);
    return res;
}

map<string, VREntityPtr> VROntology::getEntitiesByName() const { return entitiesByName; }

string VROntology::toString() {
    string res = "Taxonomy:\n";
    auto cMap = getChildrenMap();
    res += thing->toString(cMap);
    res += "Entities:\n";
    for (auto e : entities) res += e.second->toString() + "\n";
    res += "Rules:\n";
    for (auto r : rules) res += r.second->toString() + "\n";
    return res;
}

void VROntology::openOWL(string path) {
#ifndef WITHOUT_RAPTOR
    if (!exists(path)) WARN("WARNING in VROntology::openOWL, " + path + " not found!");
    VROWLImport importer;
    importer.read(shared_from_this(), path);
#endif
}

void VROntology::saveOWL(string path) {
    VROWLExport exporter;
    exporter.write(shared_from_this(), path);
}

void VROntology::addModule(VROntologyPtr onto) {
    string mod = onto->getBaseName();
    if (!onto) { cout << "VROntology::addModule Error: Ontology " << mod << " not found" << endl; return; }
    merge(onto);
    modules[mod] = onto;

    function<void (VROntologyPtr)> regMods = [&](VROntologyPtr o) {
        if (!o) return;
        for (auto s : o->getModules()) {
            modules[s.first] = s.second;
            regMods(s.second);
        }
    };
    regMods(onto);
}

void VROntology::addModule(string mod) {
    auto mgr = VRScene::getCurrent()->getSemanticManager();
    addModule( mgr->getOntology(mod) );
}

void VROntology::loadModule(string path) {
    if (!exists(path)) WARN("WARNING in VROntology::openOWL, " + path + " not found!");
    auto mgr = VRScene::getCurrent()->getSemanticManager();
    addModule( mgr->loadOntology(path) );
}

map<string, VROntologyPtr> VROntology::getModules() {
    map<string, VROntologyPtr> res;
    for (auto o : modules) if (auto O = o.second.lock()) res[o.first] = O;
    return res;
}

void VROntology::setFlag(string f) { flag = f; }
string VROntology::getFlag() { return flag; }

vector<VREntityPtr> VROntology::process(string query, bool allowAssumptions) {
    auto r = VRReasoner::create();
    r->setOption("allowAssumptions", allowAssumptions);
    return r->process(query, ptr());
}

VREntityPtr VROntology::addVec3Entity(string name, string concept_, Vec3d v) {
    return addVectorEntity(name, concept_, {::toString(v[0]), ::toString(v[1]), ::toString(v[2])});
}

void VROntology::save(XMLElementPtr e, int p) {
    if (!e) return;
    VRStorage::save(e,p);
    if (!thing) return;

    auto ontoE = e->addChild("ontology");
    ontoE->setAttribute("name", getBaseName());

    auto conceptsE = e->addChild("concepts");
    for (auto wc : concepts) {
        auto c = wc.second.lock();
        auto x = conceptsE->addChild(c->getName());
        c->save(x);
    }
}

void VROntology::load(XMLElementPtr e, VRStorageContextPtr context) { // TODO
    if (!e) return;
    VRStorage::load(e, context);

    auto conceptsE = e->getChild("concepts");
    auto ontoE = e->getChild("ontology");

    setName( ontoE->getAttribute("name"));

    for (auto el : conceptsE->getChildren()) {
        string n = el->getName();
        auto c = addConcept(n);
    }

    for (auto el : conceptsE->getChildren()) { // second pass
        string n = el->getName();
        auto c = concepts[n].lock();
        c->load(el);
    }
}


