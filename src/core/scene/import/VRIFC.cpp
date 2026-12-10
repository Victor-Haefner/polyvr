#ifndef NO_IFC

#include <ifcparse/file.h>
#include <ifcgeom/converter.h>
#include <ifcgeom/conversion_settings.h>
#include <ifcgeom/element.h>
#include <ifcgeom/kernel_registry.h>
#include <ifcgeom/representation.h>

#include "VRIFC.h"
#include "core/objects/geometry/VRGeometry.h"
#include "core/objects/geometry/VRGeoData.h"
#include "core/objects/material/VRMaterial.h"
#include "core/utils/toString.h"
#include "core/scene/import/VRSTEPCascade.h"
#include "addons/Semantics/Reasoning/VROntology.h"

#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Shape.hxx>

#include <memory>
#include <sstream>

using namespace OSG;
namespace IFCGeom = ifcopenshell::geom;

class IFCLoader {
    private:
        Color4f defaultColor = Color4f(1,0,1,1);
        VRTransformPtr root;
        VRMaterialPtr baseMat;

        VROntologyPtr ontology;
        map<express::base, VRObjectPtr> ifcObjects;

        string argVal(const ifcopenshell::attribute_value& arg) {
            if (arg.isNull()) return "";
            switch (arg.type()) {
                case ifcopenshell::Argument_STRING:
                case ifcopenshell::Argument_ENUMERATION:
                    return static_cast<string>(arg);
                case ifcopenshell::Argument_INT:
                    return toString(static_cast<int64_t>(arg));
                case ifcopenshell::Argument_DOUBLE:
                    return toString(static_cast<double>(arg));
                case ifcopenshell::Argument_BOOL:
                    return toString(static_cast<bool>(arg));
                case ifcopenshell::Argument_ENTITY_INSTANCE: {
                    auto value = static_cast<express::base>(arg).as<express::declared_type>();
                    return value ? argVal(value.get_attribute_value(0)) : "";
                }
                default:
                    return "";
            }
        }

        VREntityPtr getEntity(const express::base& instance) {
            auto object = ifcObjects.find(instance);
            return object == ifcObjects.end() ? nullptr : object->second->getEntity();
        }

        void processDefines(const express::entity& defines) {
            auto definition = defines.get_value<express::base>("RelatingPropertyDefinition", {}).as<express::entity>();
            if (!definition || !definition.declaration().is("IfcPropertySet")) return;

            vector<VREntityPtr> entities;
            for (const auto& object : defines.get_value<vector<express::base>>("RelatedObjects", {})) {
                if (auto entity = getEntity(object)) entities.push_back(entity);
            }

            for (const auto& property : definition.get_value<vector<express::base>>("HasProperties", {})) {
                auto prop = property.as<express::entity>();
                if (!prop || prop.declaration().as_entity()->attribute_index("NominalValue") < 0) continue;
                string name = prop.get_value<string>("Name", "");
                string value = argVal(prop.get("NominalValue"));
                for (auto entity : entities) entity->add("property", name + ": " + value);
            }
        }

        VRTransformPtr convertIfcSurface(IFCGeom::converter& converter, const express::base& surface) {
            if (!surface) return nullptr;
            auto shapes = converter.convert(surface);
            if (shapes.empty()) return nullptr;

            IFCGeom::native geometry(converter.settings(), surface.declaration().name(), toString(surface.id()), shapes);
            IFCGeom::serialization serialized(geometry);
            istringstream stream(serialized.brep_data());
            TopoDS_Shape shape;
            BRep_Builder builder;
            BRepTools::Read(shape, stream, builder);
            return shape.IsNull() ? nullptr : convertSTEPShape(shape);
        }

        void processConnects(IFCGeom::converter& converter, const express::entity& connects) {
            auto e = setupEntity(nullptr, connects, "Relation");
            if (!connects.declaration().is("IfcRelSpaceBoundary")) return;

            auto buildingElement = getEntity(connects.get_value<express::base>("RelatedBuildingElement", {}));
            if (buildingElement) {
                e->set("related", buildingElement->getName());
                buildingElement->add("relation", e->getName());
            }

            auto space = getEntity(connects.get_value<express::base>("RelatingSpace", {}));
            if (!space) return;
            e->set("relating", space->getName());
            space->add("relation", e->getName());

            auto connection = connects.get_value<express::base>("ConnectionGeometry", {}).as<express::entity>();
            if (!connection || !connection.declaration().is("IfcConnectionSurfaceGeometry")) return;
            auto geo = convertIfcSurface(converter, connection.get_value<express::base>("SurfaceOnRelatingElement", {}));
            if (!geo) return;

            auto spaceGeo = space->getSGObject();
            if (spaceGeo) spaceGeo->addChild(geo);
            else root->addChild(geo);
            e->setSGObject(geo);
            geo->setEntity(e);
            geo->hide();
        }

        string getName(const express::entity& element) {
            return element.get_value<string>("Name", "UNNAMED");
        }

        VREntityPtr setupEntity(VRObjectPtr obj, const express::entity& element, const string& type) {
            auto e = ontology->addEntity(getName(element), type);
            if (obj) e->setSGObject(obj);
            if (obj) obj->setEntity(e);
            e->set("type", element.declaration().name());
            e->set("gID", element.get_value<string>("GlobalId", ""));
            return e;
        }

        Color4f getColor(int faceID, const vector<int>& mat_ids, const vector<IFCGeom::taxonomy::style::ptr>& materials) {
            if (faceID < 0 || faceID >= int(mat_ids.size())) return defaultColor;
            int matID = mat_ids[faceID];
            if (matID < 0 || matID >= int(materials.size()) || !materials[matID]) return defaultColor;
            const auto& mat = *materials[matID];

            Color4f c = defaultColor;
            const auto& color = mat.get_color();
            if (color) {
                c[0] = color.r();
                c[1] = color.g();
                c[2] = color.b();
            }

            if (mat.has_transparency()) {
                c[3] = 1.0 - mat.transparency;
                baseMat->enableTransparency();
            }

            return c;
        }

        VRGeometryPtr convertGeo(const IFCGeom::triangulation_element& element) {
            const auto& mesh = element.geometry();
            const auto& verts = mesh.verts();
            const auto& norms = mesh.normals();
            const auto& faces = mesh.faces();
            const auto& mat_ids = mesh.material_ids();
            const auto& materials = mesh.materials();

            if (faces.empty()) return nullptr;

            VRGeoData data;
            for (uint i=0; i<verts.size(); i+=3) data.pushPos( Pnt3d(verts[i], verts[i+1], verts[i+2]) );
            for (uint i=0; i<norms.size(); i+=3) data.pushNorm( Vec3d(norms[i], norms[i+1], norms[i+2]) );
            for (uint i=0; i<faces.size(); i+=3) data.pushTri( faces[i], faces[i+1], faces[i+2] );

            vector<Color4f> cols = vector<Color4f>(verts.size()/3, defaultColor); // TODO: replace by material system!
            int Nfaces = faces.size()/3;
            for (int i=0; i<Nfaces; i++) {
                Color4f color = getColor(i, mat_ids, materials);
                cols[faces[3*i  ]] = color;
                cols[faces[3*i+1]] = color;
                cols[faces[3*i+2]] = color;
            }
            for (uint i=0; i<cols.size(); i++) data.pushColor( cols[i] );

            auto geo = data.asGeometry(element.name());
            geo->setMaterial(baseMat);
            const auto& m = element.transformation().data()->ccomponents();
            geo->setMatrix(Matrix4d(m(0,0), m(0,1), m(0,2), m(0,3),
                                    m(1,0), m(1,1), m(1,2), m(1,3),
                                    m(2,0), m(2,1), m(2,2), m(2,3),
                                    m(3,0), m(3,1), m(3,2), m(3,3)));
            return geo;
        }

    public:
        IFCLoader() {
            static VROntologyPtr o = 0;
            if (!o) {
                o = VROntology::create("BIM");
                VROntology::library["BIM"] = o;
                auto element = o->addConcept("Element");
                auto property = o->addConcept("Property", "Element");
                auto relation = o->addConcept("Relation", "Element");

                element->addProperty("type", "string");
                element->addProperty("gID", "string");
                element->addProperty("property", property->getName());
                element->addProperty("relation", relation->getName());

                property->addProperty("value", "string");

                relation->addProperty("relating", element->getName());
                relation->addProperty("related", element->getName());
                relation->addProperty("geometry", element->getName());
            }

            ontology = o;

            baseMat = VRMaterial::create("IFCMat");
        }

        void load(string path, VRTransformPtr res) {
            root = res;

            ifcopenshell::logger logger;
            logger.set_output(nullptr, &cout);
            unique_ptr<ifcopenshell::file> file;
            try {
                file = make_unique<ifcopenshell::file>(path, ifcopenshell::FT_AUTODETECT, false, logger);
                if (!file->good()) {
                    cout << "Unable to parse .ifc file: " << path << endl;
                    return;
                }
            } catch (const std::exception& e) {
                cerr << "IFC parse error: " << e.what() << endl;
                return;
            }

            IFCGeom::settings settings;
            settings.set("weld-vertices", false);
            auto kernel = IFCGeom::kernels::construct(file.get(), "opencascade", settings, logger);
            if (!kernel) {
                cerr << "Unable to initialize the IFC OpenCASCADE geometry kernel." << endl;
                return;
            }
            IFCGeom::converter converter(std::move(kernel), file.get(), settings, logger);

            // create objects
            auto products = file->instances_by_type("IfcProduct");
            cout << "Found " << products.size() << " products in " << path << endl;

            for (const auto& instance : products) {
                auto product = instance.as<express::entity>();
                if (!product) continue;
                cout << " product " << product.id() << endl;

                if (product.get("Name").isNull()) continue;

                VRObjectPtr obj;
                auto representation = product.get_value<express::base>("Representation", {}).as<express::entity>();
                if (representation) {
                    for (const auto& rep : representation.get_value<vector<express::base>>("Representations", {})) {
                        if (!rep) continue;
                        unique_ptr<IFCGeom::native_element> brep(converter.create_brep_for_representation_and_product(rep, product));
                        if (!brep) continue;
                        IFCGeom::triangulation_element mesh(*brep);
                        if (auto geo = convertGeo(mesh)) obj = geo;
                    }
                }

                if (!obj) obj = VRTransform::create(getName(product));
                setupEntity(obj, product, "Element");
                ifcObjects[product] = obj;
            }

            // create scenegraph
            for (const auto& object : ifcObjects) {
                auto parent = converter.mapping()->get_decomposing_entity(object.first);
                auto parentObject = ifcObjects.find(parent);
                if (parentObject != ifcObjects.end()) parentObject->second->addChild(object.second);
                else res->addChild(object.second);
            }

            // fix transformations as they are in world coordinates
            for (auto o : res->getChildren(true)) { // iterate depth last to get correct results
                auto t = dynamic_pointer_cast<VRTransform>(o);
                if (!t) continue;
                t->setMatrixTo(t->getMatrix(), res);
            }

            // hide openings and spaces
            for (const auto& object : ifcObjects) {
                const auto& type = object.first.declaration();
                if (type.is("IfcOpeningElement") || type.is("IfcSpace")) {
                    if (auto geo = dynamic_pointer_cast<VRGeometry>(object.second)) geo->setMeshVisibility(false);
                }
            }

            auto relationships = file->instances_by_type("IfcRelationship");
            cout << "Found " << relationships.size() << " relationships" << endl;
            for (const auto& instance : relationships) {
                auto relation = instance.as<express::entity>();
                if (!relation) continue;
                if (relation.declaration().is("IfcRelDefinesByProperties")) processDefines(relation);
                if (relation.declaration().is("IfcRelConnects")) processConnects(converter, relation);
            }
            ifcObjects.clear();
        }
};

void OSG::loadIFC(string path, VRTransformPtr res) {
   IFCLoader ifc;
   ifc.load(path, res);
}

#endif
