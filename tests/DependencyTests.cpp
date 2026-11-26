// Sanity checks that the header-only dependencies are wired up correctly.
#include "TestFramework.h"
#include <nlohmann/json.hpp>
#include <pocketfft_hdronly.h>
#include <Eigen/Dense>
#include <complex>
#include <vector>

TEST(JsonRoundTrip) {
    nlohmann::json j = {{"frontRadius", 50.0}, {"glass", "BK7"}};
    auto k = nlohmann::json::parse(j.dump());
    CHECK_NEAR(k["frontRadius"].get<double>(), 50.0, 0.0);
    CHECK(k["glass"] == "BK7");
}

TEST(PocketFftDeltaIsFlat) {
    using C = std::complex<double>;
    const size_t n = 8;
    pocketfft::shape_t shape{n, n};
    pocketfft::stride_t stride{ptrdiff_t(n * sizeof(C)), ptrdiff_t(sizeof(C))};
    std::vector<C> in(n * n), out(n * n);
    in[0] = 1.0;
    pocketfft::c2c(shape, stride, stride, {0, 1}, pocketfft::FORWARD, in.data(), out.data(), 1.0);
    for (auto& v : out) CHECK_NEAR(std::abs(v - C(1.0)), 0.0, 1e-12);
}

TEST(EigenIsWired) {
    Eigen::Vector3d v(1, 2, 3);
    CHECK_NEAR(v.norm(), std::sqrt(14.0), 1e-12);
}
