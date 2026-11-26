#include "Optics/Lens/lens.h"

lensE element1 = { 100,-100,1.5,100,0,0 };
lensE element2 = { 100,-100,1.5,100,20,0 };
extern std::vector<lensE> lensOrder = { element1,element2 };