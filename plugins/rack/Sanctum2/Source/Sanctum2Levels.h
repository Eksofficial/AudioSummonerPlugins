#pragma once

// Made by tests/rend.cpp levels: what each card does to the loudness (dB, the median of nine sounds) at -100, -75 .. +100 on its dial
namespace snc
{
    inline const float kLevel[23][9] =
    {
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },   // Empty
        { -1.1f, -0.6f, -0.3f, -0.2f, 0.0f, -0.4f, -1.1f, -3.3f, -7.6f },   // Veil
        { 2.5f, 1.8f, 1.1f, 0.3f, 0.0f, -1.1f, -1.3f, -0.9f, -0.1f },   // Litany
        { -1.2f, -1.0f, -0.8f, -0.5f, 0.0f, -1.2f, -1.8f, -2.2f, -2.5f },   // Hush
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -4.9f, -8.2f, -11.2f, -13.9f },   // Binding
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -0.1f, -2.6f, -7.4f, -12.6f },   // Brand
        { -5.7f, -4.8f, -3.7f, -2.2f, 0.0f, 0.0f, 0.5f, 2.5f, 5.3f },   // Undertow
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -0.3f, 0.2f, 3.2f, 7.3f },   // Apse
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },   // Measure
        { -1.7f, -1.5f, -1.2f, -0.7f, 0.0f, -0.0f, -0.0f, -0.2f, -1.2f },   // Vigil
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },   // Seal
        { -3.2f, -3.2f, -2.4f, -1.3f, 0.0f, 2.4f, 5.2f, 7.5f, 8.3f },   // Strike
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.8f, -3.0f, -3.3f, -3.3f },   // Choir
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 0.6f, 1.4f, 2.5f },   // Echoes
        { -2.4f, -2.4f, -2.2f, -1.5f, 0.0f, 1.2f, 3.2f, 5.0f, 6.8f },   // Gilding
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -0.2f, -4.3f, -9.6f, -15.1f },   // Shackle
        { 0.3f, 0.7f, 1.5f, 2.7f, 0.0f, 4.0f, 2.6f, 0.5f, -1.1f },   // Covenant
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.3f, -2.8f, -4.2f, -6.6f },   // Scroll
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 6.0f, 11.0f, 14.8f, 21.6f },   // Shear
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 1.8f, 3.3f, 4.8f },   // Wings
        { -2.1f, -1.6f, -1.1f, -0.7f, 0.0f, 0.0f, 0.9f, 3.3f, 5.5f },   // Absolve
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -3.2f, -6.3f, -9.4f, -12.4f },   // Pilgrim
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -7.7f, -13.7f, -19.3f, -22.4f },   // Flagellant
    };
}
