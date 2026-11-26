#include <iostream>

#include "Core/Math/Types.h"
#include "Optics/Lens/lensProp.h"

#include "Optics/OpticsCore.h"
#include "Optics/Lens/lens.h"
#include "imgui.h"
#include <vector>
#include "Rendering/Viewports/ViewTransform2D.h"

namespace ls {

	ray ApplyTransform(ray in, lensE lens) {
		matrix mIn;
		mIn.size = { 2,1 };
		mIn.table = { in.y,in.theta };

		matrix FeTransfrom;
		FeTransfrom.size = { 2,2 };
		FeTransfrom.table =
		{ 1,                                 0,
		 (in.n - lens.n) / (lens.n * lens.Rfe),      (in.n) / (lens.n)
		};

		matrix inter = FeTransfrom.multi(mIn);

		matrix ReTransfrom;
		ReTransfrom.size = { 2,2 };
		ReTransfrom.table =
		{ 1,                                 0,
		 (lens.n - in.n) / (in.n * lens.Rbe),      (lens.n) / (in.n)
		};

		matrix mOut = ReTransfrom.multi(inter);

		ray out = { in.x,mOut.v(0,0),mOut.v(1,0),1 };
		return out;
	}



	void simulateRays(ImDrawList* dl, const ViewTransform2D& view, P2 vc,
		const std::vector<ImVec2>& starts,     // WORLD (z, y) mm
		const std::vector<float>& angles,
		const std::vector<ImU32>& colors) {
		auto toScreen = [&](double z, double y) {
			P2 s = view.WorldToScreen({ z, y }, vc);
			return ImVec2(static_cast<float>(s.x), static_cast<float>(s.y));
			};

		for (size_t i = 0; i < starts.size(); ++i) {
			ray cur = { starts[i].x, starts[i].y, angles[i], 1.0 };
			std::vector<ImVec2> points;
			points.push_back(toScreen(cur.x, cur.y));

			for (size_t j = 0; j < lensOrder.size(); ++j) {
				if (lensOrder[j].x <= cur.x) continue;             // lens is behind the ray

				cur.y += (lensOrder[j].x - cur.x) * std::tan(cur.theta);   // fly to the lens
				cur.x = lensOrder[j].x;
				points.push_back(toScreen(cur.x, cur.y));

				cur = ApplyTransform(cur, lensOrder[j]);
			}

			const double endDist = 500.0;                          // relative to where the ray is now
			points.push_back(toScreen(cur.x + endDist, cur.y + endDist * std::tan(cur.theta)));

			for (size_t k = 0; k + 1 < points.size(); ++k)
				dl->AddLine(points[k], points[k + 1], colors[i], 2.0f);
		}
	}




}