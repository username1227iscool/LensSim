#include <glad/glad.h>
#include <vector>
#include <cstdint>
#include <cmath>
#include <imgui.h>
#include "Rendering/ImageCore.h"
#include "Core/Math/Types.h"
#include "Simulation/RayTracing/RayDist.h"


unsigned int imageTexture = 0;



Image CreateTestImage(int width, int height)
{
    Image image;
    image.width = width;
    image.height = height;
    image.pixels.resize(width * height * 3);

    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            int index = (y * width + x) * 3;

            ls::color c = sim::tracePix(x,y);

            image.pixels[index + 0] = (uint8_t)(c.r);
            image.pixels[index + 1] = (uint8_t)(c.g);
            image.pixels[index + 2] = (uint8_t)(c.b);
        }
    }

    return image;
}

GLuint CreateImageTexture(const Image& image)
{
    GLuint texture;

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER, GL_LINEAR);

    glTexParameteri(GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glTexParameteri(GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);

    glTexParameteri(GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGB8,
        image.width,
        image.height,
        0,
        GL_RGB,
        GL_UNSIGNED_BYTE,
        image.pixels.data()
    );

    glBindTexture(GL_TEXTURE_2D, 0);

    return texture;
}
