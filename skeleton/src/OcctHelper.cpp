#include "OcctHelper.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#if defined(APP_WITH_OPENCASCADE) && __has_include(<BRepPrimAPI_MakeBox.hxx>) && __has_include(<BRepGProp.hxx>) && __has_include(<GProp_GProps.hxx>)
#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable: 4100 4127 4146 4244 4245 4267 4458 4702 4706 4996)
#endif
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <GProp_GProps.hxx>
#if __has_include(<STEPControl_Reader.hxx>) && __has_include(<BRepMesh_IncrementalMesh.hxx>) && __has_include(<TopExp_Explorer.hxx>) && __has_include(<BRep_Tool.hxx>) && __has_include(<Bnd_Box.hxx>) && __has_include(<BRepBndLib.hxx>)
#include <BRepBndLib.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <Poly_Triangulation.hxx>
#include <STEPControl_Reader.hxx>
#include <TopAbs_Orientation.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Pnt.hxx>
#define OCCT_STEP_ENABLED 1
#endif
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#define OCCT_HELPER_ENABLED 1
#endif

namespace showcase {

std::string occtRunBoxVolumeDemo() {
#ifdef OCCT_HELPER_ENABLED
	std::ostringstream ss;
	const TopoDS_Shape box = BRepPrimAPI_MakeBox(10.0, 20.0, 30.0).Shape();
	GProp_GProps props;
	BRepGProp::VolumeProperties(box, props);
	ss << "[OpenCASCADE] BRep box (10x20x30) Volume=" << props.Mass() << "\n";
	return ss.str();
#else
	return "[OpenCASCADE] not enabled/installed\n";
#endif
}

OcctTriMesh occtLoadStepMesh(const std::string& path) {
	OcctTriMesh out;
#ifdef OCCT_STEP_ENABLED
	STEPControl_Reader reader;
	const IFSelect_ReturnStatus st = reader.ReadFile(path.c_str());
	if (st != IFSelect_RetDone) {
		out.status = "[OpenCASCADE] Failed to read STEP file: " + path;
		return out;
	}
	const int roots = reader.TransferRoots();
	if (roots <= 0) {
		out.status = "[OpenCASCADE] No transferable roots in STEP file.";
		return out;
	}
	const TopoDS_Shape shape = reader.OneShape();
	if (shape.IsNull()) {
		out.status = "[OpenCASCADE] Empty shape in STEP file.";
		return out;
	}
	Bnd_Box box;
	BRepBndLib::Add(shape, box);
	double defl = 0.25;
	if (!box.IsVoid()) {
		double x0, y0, z0, x1, y1, z1;
		box.Get(x0, y0, z0, x1, y1, z1);
		const double diag = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
		if (diag > 1e-6) defl = (std::max)(1e-4, diag * 0.004);
	}
	BRepMesh_IncrementalMesh mesher(shape, defl, false, 0.5, true);

	for (TopExp_Explorer exp(shape, TopAbs_FACE); exp.More(); exp.Next()) {
		const TopoDS_Face face = TopoDS::Face(exp.Current());
		TopLoc_Location loc;
		const Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
		if (tri.IsNull()) continue;

		const gp_Trsf tr = loc.Transformation();
		const unsigned int baseIdx = static_cast<unsigned int>(out.vertices.size());
		const int nbNodes = tri->NbNodes();
		for (int i = 1; i <= nbNodes; ++i) {
			gp_Pnt p = tri->Node(i);
			p.Transform(tr);
			out.vertices.push_back({ p.X(), p.Y(), p.Z() });
		}
		const bool rev = (face.Orientation() == TopAbs_REVERSED);
		const int nbTris = tri->NbTriangles();
		for (int i = 1; i <= nbTris; ++i) {
			int n1, n2, n3;
			tri->Triangle(i).Get(n1, n2, n3);
			if (rev) std::swap(n2, n3);
			out.triangles.push_back({
				baseIdx + static_cast<unsigned int>(n1 - 1),
				baseIdx + static_cast<unsigned int>(n2 - 1),
				baseIdx + static_cast<unsigned int>(n3 - 1)
			});
		}
	}
	std::ostringstream ss;
	ss << "[OpenCASCADE] Loaded STEP: " << out.vertices.size() << " vertices, " << out.triangles.size() << " triangles";
	out.status = ss.str();
#else
	(void)path;
	out.status = "[OpenCASCADE] STEP reader not enabled/installed";
#endif
	return out;
}

} // namespace showcase
