#pragma once

#include "../assets/shader.hpp"
#include "font.hpp"

#include <SDL3/SDL_rect.h>
#include <memory>
#include <string>
#include <vector>

namespace NEX::GL::MTSDF
{
    struct Text
    {
        std::shared_ptr<Font> font;
        std::string text;
        SDL_FRect box = {0.0f, 0.0f, 0.0f, 0.0f};
        SDL_FPoint pos = {0.0f, 0.0f}, off = {0.0f, 0.0f}, scale = {1.0f, 1.0f};
        float size = 1.0f;
        SDL_Color color = {255, 255, 255, 255};

        GLuint vbo = 0;
        std::vector<float> vertexData;

        Text(std::shared_ptr<Font>, const std::string&);
        ~Text();

        SDL_FRect get_bounding_box(void);
        void draw(std::unique_ptr<GL::Shader>& = GL::MTSDF::Font::default_shader);
    };
} // namespace NEX::GL::MTSDF
