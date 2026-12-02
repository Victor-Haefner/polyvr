#ifndef patch_H_INCLUDED
#define patch_H_INCLUDED

#include "path.h"
#include "VRMathFwd.h"
#include "core/objects/VRObjectFwd.h"
#include "core/objects/material/VRMaterialFwd.h"

OSG_BEGIN_NAMESPACE;
using namespace std;

class Patch : public VRStorage {
    public:
        template <int S>
        struct bezVRPolygon : VRStorage {
            vector<Vec3d> p;// EckPunkte
            vector<Vec3d> n;// Normale
            vector<Vec2d> tex;// tex coords

            VRGeometryPtr geo;// eigentliche Geometrie

            int N = 0;//auflösung
            bool wired = false;

            bezVRPolygon();
            ~bezVRPolygon();
            void initVRPolygon();
        };

        // instantiate the template
        bezVRPolygon<1> bp1;
        bezVRPolygon<2> bp2;
        bezVRPolygon<3> bp3;
        bezVRPolygon<4> bp4;

        using bez3VRPolygonPtr = shared_ptr<bezVRPolygon<3>>;
        using bez4VRPolygonPtr = shared_ptr<bezVRPolygon<4>>;

        vector< bez3VRPolygonPtr > bez3Patches;
        vector< bez4VRPolygonPtr > bez4Patches;

        VRTransformPtr surface;

    private:
        Vec3d projectInPlane(Vec3d v, Vec3d n, bool keep_length, bool normalize);
        Vec3d reflectInPlane(Vec3d v, Vec3d n);

        VRMaterialPtr setupMaterial(bool wire);
        VRGeometryPtr makeTrianglePlane(int N, bool wire = false);
        VRGeometryPtr makeQuadPlane(int N, bool wire = false);

        void calcBezQuadPlane(bezVRPolygon<4>& q, vector<Vec3d> handles, bool normalizeNorms);
        void calcBezTrianglePlane(bezVRPolygon<3>& q, bool normalizeNorms);

    public:
        Patch();
        ~Patch();

        static PatchPtr create();

        VRTransformPtr getSurface();

        Vec3d getClosestPoint(Vec3d p);
        PosePtr getClosestPose(Vec3d p);
        float getDistance(Vec3d p);

        //iteriert über die flächen der geometrie und macht bezierflächen hin
        VRTransformPtr fromTriangle(vector<Vec3d> positions, vector<Vec3d> normals, int N, bool wire = false);
        VRTransformPtr fromQuad(vector<Vec3d> positions, vector<Vec3d> normals, int N, bool wire = false);
        VRTransformPtr fromFullQuad(vector<Vec3d> positions, vector<Vec3d> normals, vector<Vec3d> handles, int N, bool wire = false);
        VRTransformPtr fromGeometry(VRGeometryPtr geo, int N, bool wire = false);

        void recompute(VRStorageContextPtr context = 0);
};

OSG_END_NAMESPACE;

#endif // patch_H_INCLUDED
