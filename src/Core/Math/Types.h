#pragma once
// Math types shared by the whole optical engine. Eigen-backed, no GL/UI deps.
#include <Eigen/Dense>
#include <vector>
#include "Core/Log/Log.h"

namespace ls {
using Vec2 = Eigen::Vector2d;
using Vec3 = Eigen::Vector3d;
using Mat3 = Eigen::Matrix3d;

// Optical axis convention: +Z, light travels left -> right. Units: millimetres.
inline const Vec3 kOpticalAxis = Vec3(0.0, 0.0, 1.0);

struct ray {
	double x, y, theta, n;

	void printContent() {
		LS_INFO("x: {}, y: {}, theta: {}, n: {}",x,y,theta,n);
	}
};
struct advRay {
	double x, y, z, thetaX, thetaY, n;

	void printContent() {
		LS_INFO("x: {}, y: {}, z: {}, theta x: {}, theta y: {}, n: {}", x, y, z, thetaX, thetaY, n);
	}
	std::vector<advRay> cloneSpread(int count, float spreadDist)
	{
		std::vector<advRay> rays;

		if (count <= 0)
			return rays;

		rays.reserve(count);

		for (int i = 0; i < count; i++)
		{
			double a = 2.0 * 3.14159265359 * i / count;

			// Gradually increase the spread from the center.
			double b = spreadDist * (double)(i + 1) / count;

			double thetaX = b * cos(a);
			double thetaY = b * sin(a);

			rays.push_back({ 0, 0, 0, thetaX, thetaY, 1.0 });
		}

		return rays;
	}
};



struct matrix {
	std::vector<int> size;// r, c
	std::vector<double> table;
	
	double v(int r ,int c) {
		return table[(r*size[1])+c];
	}

	matrix multi(matrix r) {
		matrix out;
		out.size = { size[0],r.size[1]};

		out.table = 
		{v(0,0) * r.v(0,0)   +   v(0,1) * r.v(1,0), 
		 v(1,0) * r.v(0,0)   +   v(1,1) * r.v(1,0)};

		return out;
	}
};
struct point {
	double x, y;
};
struct color {
	float r, g, b;
};

}
