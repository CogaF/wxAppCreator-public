#pragma once

#include <string>
#include <vector>

namespace showcase {

struct OcctTriMesh {
	struct Vec3 { double x, y, z; };
	struct Tri { unsigned int a, b, c; };
	std::vector<Vec3> vertices;
	std::vector<Tri> triangles;
	std::string status;
};

std::string occtRunBoxVolumeDemo();
OcctTriMesh occtLoadStepMesh(const std::string& path);

} // namespace showcase
