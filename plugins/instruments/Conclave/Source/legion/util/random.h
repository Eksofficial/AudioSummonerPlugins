#pragma once

// Copyright 2012 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
// Changed for Conclave:
//
// Conclave, Legion: the random numbers of the ported engines. One stream a voice: SpiritLegion puts its own state here before it renders
// and takes it back afterwards, so notes repeat exactly and voices on other threads do not disturb each other.
#include <cstdint>

namespace legion_util
{
    class Random
    {
    public:
        static std::uint32_t& state() { static thread_local std::uint32_t s = 0x21; return s; }
        static void Seed (std::uint32_t seed) { state() = seed; }
        static std::uint32_t GetWord() { auto& s = state(); s = s * 1664525u + 1013904223u; return s; }
        static std::int16_t GetSample() { return static_cast<std::int16_t> (GetWord() >> 16); }
        static float GetFloat() { return static_cast<float> (GetWord()) / 4294967296.0f; }
    };
}
