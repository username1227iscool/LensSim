#include <iostream>

#include "Core/Math/Types.h"
#include "Optics/Lens/lensProp.h"

namespace ls {

ray ApplyTransform(ray in,matrix transfrom,lensE lens) {
	matrix mIn;
	mIn.size = {2,1};
	mIn.table = {in.y,in.theta};

	matrix FeTransfrom;
	FeTransfrom.size = { 2,2 };
	FeTransfrom.table =
	{ 1,                                 0,
	 (in.n-lens.n)/(lens.n*lens.Rfe),      (in.n)/(lens.n)
	};

	matrix inter = FeTransfrom.multi(mIn);

	matrix ReTransfrom;
	ReTransfrom.size = {2,2};
	ReTransfrom.table =
	{ 1,                                 0,
	 (lens.n - in.n) / (in.n * lens.Rbe),      (lens.n) / (in.n)
	};

	matrix mOut = ReTransfrom.multi(inter);

	ray out = {in.x,mOut.v(0,0),mOut.v(1,0),1};
	return out;
}

}