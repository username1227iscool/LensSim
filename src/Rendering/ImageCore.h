#pragma once

#include <vector>
#include <cstdint>

struct Image
{
    int width;
    int height;
    std::vector<uint8_t> pixels;
};

extern unsigned int imageTexture;

Image CreateTestImage(int width, int height);
unsigned int CreateImageTexture(const Image& image);