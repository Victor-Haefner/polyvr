#ifndef VRPIPESYSTEM_H_INCLUDED
#define VRPIPESYSTEM_H_INCLUDED

#include <map>
#include <vector>
#include <atomic>
#include <OpenSG/OSGConfig.h>
#include "../VREngineeringFwd.h"
#include "core/math/VRMathFwd.h"
#include "core/utils/VRFunctionFwd.h"
#include "core/utils/VRUtilsFwd.h"
#include "core/objects/geometry/VRGeometry.h"
#include "addons/Semantics/VRSemanticsFwd.h"

using namespace std;
OSG_BEGIN_NAMESPACE;

constexpr double pipeAtmosphericPressure = 101325.0; // Pa

class VRFluidComposition {
    public:
        struct ParticleBin {
            string ID;
            double sizeMin;
            double sizeMax;
            double density;
            double volumeFraction;

            void toXML(XMLElementPtr n);
            void fromXML(XMLElementPtr n);
        };

        double temperature = 20.0;
        double baseDensity = 1000.0; // kg / m3 at 20 C
        double baseViscosity = 1e-3; // Pa s at 20 C
        double effectiveDensity = 1000.0; // kg / m3
        double effectiveViscosity = 1e-3; // Pa s

        map<string, ParticleBin> particles;

        void updateThermalDependencies();

        void mixIn(const VRFluidComposition& fluid, const double& percentage);
        void fromEntity(VREntityPtr e);
        bool toEntity(VREntityPtr e);

        double computeFluidMass(double Volume);
        double computeParticlesMass(double Volume);

        void toXML(XMLElementPtr n);
        void fromXML(XMLElementPtr n);
};

class VRPipeEnd {
    public:
        VRPipeSegmentWeakPtr pipe;
        int nID = -1;

        // parameters
        double offsetHeight = 0.0; // used for tank offset

        // computed geometry
        double height = 0.0;
        double heightMax = 0.0;
        Vec3d offset; // offset relative to node center

        // solver
        int stateID = -1;
        double conductance = 0.0; // half-pipe, m³/(s Pa)
        double pressureOffset = 0.0; // gravity and previous momentum, Pa
        double headFlow = 0.0;
        double maxFlow = 0.0;

        // visualization
        double flowForce = 0.0;
        double flowClamp = 0.0;

        // state parameters
        double pressure = pipeAtmosphericPressure; // absolute Pa
        double elevation() const { return (height + heightMax) * 0.5; }
        double hydraulicHead = 0.0;
        bool pressurized = false;
        double flow = 0.0;

        VRFluidComposition fluid;

    public:
        VRPipeEnd(VRPipeSegmentPtr s, int nID, double height = 0.0);
        ~VRPipeEnd();

        void updateGeometry(GraphPtr graph);
        void setInitialHead();

        static VRPipeEndPtr create(VRPipeSegmentPtr s, int nID, double height = 0.0);

        void toXML(XMLElementPtr n);
        void fromXML(XMLElementPtr n);
};

class VRPipeSegment {
    public:
        int eID = 0;
        int createdFrame = 0;

        // parameters
        double radius = 0.0;
        double gravity = 9.81;
        int materialID = 0;
        int environmentID = 0;

        // computed geometry
        double length = 0.0;
        double area = 0.0;
        double volume = 0.0;
        double fluidMin = 0.0;
        double fluidMax = 0.0;
        double zRadius = 0.0;

        // computed parameters
        double resistanceLaminar = 0.0;
        double resistanceTurbulent = 0.0;

        // solver
        int stateID = -1;
        double imbalanceFluidFlow = 0.0;

        // visualization
        double lastVizLevel = -1.0;

        // state parameters
        double level = 0.0;
        double fluidLvl = 0.0;
        double pressure = pipeAtmosphericPressure; // absolute Pa at the pipe center
        double hydraulicHead = 0.0;
        bool pressurized = false;
        double regime = 1.0; // 0 laminar, 1 turbulent
        double missingFluidVolume = 0.0;
        double excessFluidVolume = 0.0;

        VRFluidComposition fluid;
        VRPipeEndWeakPtr end1;
        VRPipeEndWeakPtr end2;

        double computeExchange(double hole, VRPipeSegmentPtr other, double dt, bool p1, bool op1);

    public:
        VRPipeSegment(int eID, double radius, double length, double level);
        ~VRPipeSegment();

        static VRPipeSegmentPtr create(int eID, double radius, double length, double level);
        VRPipeEndPtr otherEnd(VRPipeEndPtr e);

        double elevation() const { return (fluidMin + fluidMax) * 0.5; }
        double gravityPressure(const VRPipeEnd& end) const {
            return fluid.effectiveDensity * gravity * (elevation() - end.elevation());
        }
        double drivingPressure(const VRPipeEnd& from, const VRPipeEnd& to) const {
            return from.pressure - to.pressure + fluid.effectiveDensity * gravity * (from.elevation() - to.elevation());
        }
        void updateHeads();
        double computeRegime(double Q);
        void updateResistance(double friction);
        void setLevel(double lvl);
        void updateGeometry(GraphPtr graph, double friction);

        double fluidVolume();
        double computePressureResistance(const double& flow);
        double computeEffectiveResistance(const double& flow); // head units for existing callers

        void toXML(XMLElementPtr n);
        void fromXML(XMLElementPtr n);
};

class VRPipeNode {
    public:
        int nID = 0;
        int chainID = -1;
        int chainGrpID = -1;
        int stateID = -1;
        VREntityPtr entity;
        string name;
        vector<VRPipeEndPtr> pipes;
        VRAnimCbPtr userCb;

        // for control valves
        map<int, int> endsGroup; // key is pipe end i, value is group ID
        map<int, vector<VRPipeEndPtr>> endGroups; // key is group ID
        map<int, double> pathOpenings;

    public:
        VRPipeNode(VREntityPtr entity);
        ~VRPipeNode();

        static VRPipeNodePtr create(VREntityPtr entity);

        void toXML(XMLElementPtr n);
        void fromXML(XMLElementPtr n);
};

struct VRPipeState {
    struct Environment {
        double temperature = 20.0;
        double volume = 100.0;
        double outsideTemperature = 20.0;
        double heatLossCoefficient = 0.001; // 1/s

        void toXML(XMLElementPtr n);
        void fromXML(XMLElementPtr n);
    };

    struct Material {
        double thermalConductance = 10.0;
        double friction = 0.02;

        void toXML(XMLElementPtr n);
        void fromXML(XMLElementPtr n);
    };

    using EnvironmentPtr = shared_ptr<Environment>;
    using MaterialPtr = shared_ptr<Material>;

    GraphPtr graph;
    VROntologyPtr ontology;

    map<int, VRPipeNodePtr> nodes;
    map<int, VRPipeSegmentPtr> segments;
    map<int, vector<int>> nodeChains;
    vector<EnvironmentPtr> environments;
    vector<MaterialPtr> materials;
};

class VRPipeSystem : public VRTransform {
	private:
        VRMutexPtr modelMutex;
        VRUpdateCbPtr updateCb;
        VRObjectPtr visuals;
        VRAnalyticGeometryPtr inspectionTool;
        int inspected = -1;

        bool doVisual = false;
        atomic<bool> rebuildMesh = true;
        float spread = 0.1;
        double latency = 0.001;
        vector<string> layers = { "p", "d", "v", "n" };
        double colorTempMin = 20.0;
        double colorTempMax = 100.0;

        atomic<double> timeScale = 1.0;
        atomic<double> simTime = 0.0;
        atomic<double> simulationFPS = 0.0;
        bool debugVerbose = false;
        const double gravity = 9.81;
        const double atmosphericPressure = pipeAtmosphericPressure;

        double defaultDensity = 1000.0; // kg / m3
        double defaultViscosity = 1e-3; // Pa.s at 20 C

        map<string, int> nodesByName;

        VRPipeState workState;
        VRPipeState mainState;
        unsigned long long modelRevision = 0;
        bool workMeshChanged = false;

        void prepareWorkState(bool full = false);
        void publishWorkState(const VRPipeState& result);
        void applyNodePose(VRPipeState& state, int nID, PosePtr p, int frame);

        void initOntology();

        vector<VRPipeSegmentPtr> getPipes(int nID);
        vector<VRPipeSegmentPtr> getInPipes(int nID);
        vector<VRPipeSegmentPtr> getOutPipes(int nID);

        double clamp(double x, double a, double b, bool warn = false, string label = "");

        bool goesIn(VRPipeSegmentPtr s, int nID);
        bool goesOut(VRPipeSegmentPtr s, int nID);
        VREntityPtr getEntity(string name);
        VRMaterialPtr setupMaterial();

        void computeEndOffset(VRPipeEndPtr e);

        struct SimulationThread;
        unique_ptr<SimulationThread> simulationThread;

        double simulate(double scale);
        void notifyNode(const VRAnimCbPtr& callback, double value);

        void updateNodePaths();
        void updateNodeChains();
        void assignBoundaryPressures(double dt, double dT);
        bool solveNodePressures(double dt);
        void computePressureFlows(double dt);
        void computeMaxFlows(double dt);
        void updateLevels(double dt);
        void updatePressurization(double dt);
        void computeFlowMixing(double dt);
        void radiateHeat(double dt);
        void updateThermalDependencies(double dt);
        void updateGauges(double dt);
        void updateRegimes(double dt);

	public:
		VRPipeSystem();
		~VRPipeSystem();

		static VRPipeSystemPtr create();
		VRPipeSystemPtr ptr();

        GraphPtr getGraph();
        VROntologyPtr getOntology();

        void setDefaultDensity(double d);
        void setDefaultViscosity(double v);

		int addNode(string name, PosePtr pos, string type, map<string, string> params);
		int addSegment(double radius, int n1, int n2, double level, double h1, double h2);
		void remNode(int nID);
		void remSegment(int eID);
		int getNode(string name);
		string getNodeName(int nID);
		VREntityPtr getNodeEntity(int nID);
		int getSegment(int n1, int n2);

		void setNodePose(int nID, PosePtr p);
        int disconnect(int nID, int sID);
        int insertSegment(int nID, int sID, float radius);
        int splitSegment(int sID);
		void setFlowParameters(float latency);

		void setDoVisual(bool b, float spread = 0.1);
		void setTemperatureVisualScale(double T1, double T2);
		void setVisuals(vector<string> layers);
		void setTimeScale(double s);
		double getSimulationTime();
		double getFPS();
        void queueEdit(VRUpdateCbPtr edit);

		void update();
		void updateVisual();
		void updateInspection(int nID);

		PosePtr getNodePose(int i);
		double getPipeRadius(int i);
		double getSegmentPressure(int i);
		Vec2d getSegmentGradient(int i);
		double getSegmentDensity(int i);
		Vec2d getSegmentFlow(int i);
		Vec2d getSegmentHeadFlow(int i);
		Vec2d getSegmentHead(int i);
		Vec2d getSegmentTemperature(int i);
		double getTankPressure(int nID);
		double getTankDensity(int nID);
		double getTankLevel(int nID);
		double getPump(int nID);
		double getValveState(int nID);

		void setValve(int nID, double b);
		void setPump(int nID, double h, bool io);
		void setTankPressure(int nID, double p);
		void setTankTemperature(int nID, double p);
		void setTankDensity(int nID, double p);
		void setOutletDensity(int nID, double p);
		void setOutletPressure(int nID, double p);
		void setPipeRadius(int i, double r);
		void setPipePressure(int i, double p1, double p2);
		void setPipeTemperature(int i, double t);
		void setPipeLevel(int i, double l);
		void setPipeFlow(int i, double f1, double f2);

		void addFluidParticleBin(int i, string type, Vec2d sizeRange, double density);
		double getFluidParticles(int i, string type);
		void setFluidParticles(int i, string type, double volFrac);
		void addTankParticles(int i, string type, double mass);
		double removeTankParticles(int i, string type, double part);

		void addControlValvePath(int i, int A, int B, double x0, double xs, double K);

		int addMaterial();
		void setSegmentMaterial(int sID, int mID);
		void setMaterialFriction(int mID, double f);
		void setMaterialThermalConductivity(int mID, double c);

		int addEnvironment();
		void setSegmentEnvironment(int sID, int eID);
		void setEnvironmentVolume(int eID, double V);
		void setEnvironmentTemperature(int eID, double T);
		void setEnvironmentHeatloss(int eID, double H, double Tout);
		double getEnvironmentTemperature(int eID);


		void setNodeCb(int i, VRAnimCbPtr cb);

		Vec2d computeTotalMass();
        void printSystem();

        string createSnapshot();
        void applySnapshot(string snapshot);
};

OSG_END_NAMESPACE;

#endif //VRPIPESYSTEM_H_INCLUDED
