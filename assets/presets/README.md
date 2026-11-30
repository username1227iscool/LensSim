# assets/presets
Ready-made lenses. Open them with File > Open preset. Presets are never overwritten by Save.
All are monochromatic (one refractive index per glass) and spherical-surface only.

## From published prescriptions (typed from widely circulated textbook/sample tables, checked here)
- cooke_triplet_50mm_f5            3 elements, EFL 50 mm, f/5, about +-20 deg field
- cooke_triplet_135mm_f5_portrait  the same design scaled x2.7: the classic short-telephoto/portrait use of a triplet
- double_gauss_93mm                6 elements, 4 groups (two cemented doublets + stop), f/2.9, covers about +-14 deg
- double_gauss_50mm_f29_normal_prime  the same design scaled to 50 mm: the layout behind most fast "normal" lenses.
                                   Covers about 28 deg (an APS-C / Super 35 sized image). A cinema 50 mm prime would
                                   be a different, proprietary prescription; this is the classic architecture only.

## Designed with this program's optimiser (educational; not manufacturer data)
- retrofocus_wide_35mm_f4          8 elements: two negative menisci in front of a Gauss-type group. f/4, +-22 deg
                                   (a 35 mm lens on an APS-C camera). Back focal distance equals the focal length.
- petzval_portrait_85mm_f4         4 elements: front cemented doublet, stop, rear air-spaced pair. About f/3.9, +-14 deg.
                                   Very sharp in the centre, long barrel, classic portrait/projector layout.
- telephoto_200mm_f8               4 elements (two cemented doublets). 200 mm in a package 0.9x as long as the focal length.
- achromat_refractor_500mm_f8      the cemented doublet scaled to a 500 mm telescope objective, stopped to f/8
- achromat_cemented_doublet_f100   crown+flint cemented pair; curvatures optimised for the smallest on-axis spot
                                   at one wavelength (no dispersion modelled, so colour correction is not shown)

## Simple teaching lenses
- biconvex_f100, biconvex_f100_stopped_to_f5, plano_convex_curved_first_f100, plano_convex_flat_first_f100,
  biconcave_f-100_diverging, two_lenses_f100_f100
- telephoto_layout_f100, retrofocus_layout_f35: two-lens layouts showing WHERE the focus lands. Uncorrected.

Not included: a fisheye. A true 180 degree fisheye needs a carefully engineered starting prescription (for example
from a patent); the optimiser could not grow a workable one from scratch, so none is shipped rather than a fake one.
Anamorphic lenses need cylindrical optics, which this program cannot represent yet.
