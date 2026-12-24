#pragma once

// Copyright 2021 Emilie Gillet.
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
// Changed for Conclave: joined into one header, conditions resolved, brand names in comments removed.

#include "../util/dsp.h"
#include "operator.h"
#include <algorithm>

// FM Algorithms and how to render them.





namespace legion {

namespace fm {

// Number of algorithms as a function of the number of operators.
template<int num_operators> struct NumAlgorithms { enum { N = 1 }; };
template<> struct NumAlgorithms<4> { enum { N = 8 }; };
template<> struct NumAlgorithms<6> { enum { N = 32 }; };

template<int num_operators>
class Algorithms {
 public:
  Algorithms() = default;
  ~Algorithms() { }
  
  enum {
    NUM_ALGORITHMS = NumAlgorithms<num_operators>::N
  };
  
  enum OpcodeFlags {
    DESTINATION_MASK = 0x03,
    SOURCE_MASK = 0x30,
    SOURCE_FEEDBACK = 0x30,
    ADDITIVE_FLAG = 0x04,
    FEEDBACK_SOURCE_FLAG = 0x40,
  };
  
  // Four bytes: the table holds one per operator for every algorithm (192
  // for six operators), and with a function pointer and three ints it was
  // 3 KB of RAM. The renderer is an index into renderers_ instead.
  struct RenderCall {
    uint8_t renderer;
    uint8_t n;
    uint8_t input_index;
    uint8_t output_index;
  };
  
  inline void Init() {
    for (int i = 0; i < NUM_ALGORITHMS; ++i) {
      Compile(i);
    }
  }
  
  inline const RenderCall& render_call(int algorithm, int op) const {
    return render_call_[algorithm][op];
  }
  
  inline RenderFn render_fn(const RenderCall& call) const {
    return renderers_[call.renderer].render_fn;
  }

  inline bool is_modulator(int algorithm, int op) const {
    return opcodes_[algorithm][op] & DESTINATION_MASK;
  }
  
 private:
  struct RendererSpecs {
    int n;
    int modulation_source;
    bool additive;
    RenderFn render_fn;
  };
     
  // The index of the renderer for this chain in renderers_, or -1.
  inline int GetRenderer(int n, int modulation_source, bool additive) {
    for (const RendererSpecs* r = renderers_; r->n; ++r) {
      if (r->n == n && \
          r->modulation_source == modulation_source && \
          r->additive == additive) {
        return static_cast<int>(r - renderers_);
      }
    }
    return -1;
  }
  
  inline void Compile(int algorithm) {
    const uint8_t* opcodes = opcodes_[algorithm];
    for (int i = 0; i < num_operators; ) {
      uint8_t opcode = opcodes[i];

      int n = 1;
    
      while (i + n < num_operators) {
        uint8_t from = opcodes[i + n - 1];
        uint8_t to = (opcodes[i + n] & SOURCE_MASK) >> 4;

        bool has_additive = from & ADDITIVE_FLAG;
        bool broken = (from & DESTINATION_MASK) != to;

        if (has_additive || broken) {
          if (to == (opcode & DESTINATION_MASK)) {
            // If the same modulation happens to be reused by subsequent
            // operators (algorithms 19 to 25), discard the chain.
            n = 1;
          }
          break;
        }
        ++n;
      }
    
      // Try to find if a pre-compiled renderer is available for this chain.
      for (int attempt = 0; attempt < 2; ++attempt) {
        uint8_t out_opcode = opcodes[i + n - 1];
        bool additive = out_opcode & ADDITIVE_FLAG;
      
        int modulation_source = -3;
        if (!(opcode & SOURCE_MASK)) {
          modulation_source = -1;
        } else if ((opcode & SOURCE_MASK) != SOURCE_FEEDBACK) {
          modulation_source = -2;
        } else {
          for (int j = 0; j < n; ++j) {
            if (opcodes[i + j] & FEEDBACK_SOURCE_FLAG) {
              modulation_source = j;
            }
          }
        }
        const int renderer = GetRenderer(n, modulation_source, additive);
        if (renderer >= 0) {
          RenderCall* call = &render_call_[algorithm][i];
          call->renderer = static_cast<uint8_t>(renderer);
          call->n = n;
          call->input_index = (opcode & SOURCE_MASK) >> 4;
          call->output_index = out_opcode & DESTINATION_MASK;
          // printf("  Algo %02d. Op %d uses renderer (%d, %d, %d)\n",
          //        algorithm + 1,
          //        num_operators - i,
          //        n, modulation_source, additive);
          break;
        } else {
          // printf("! Algo %02d. Op %d: no renderer for (%d, %d, %d)\n",
          //        algorithm + 1,
          //        num_operators - i,
          //        n, modulation_source, additive);
          if (n == 1) {
            // assert(false);
          } else {
            n = 1;
          }
        }
      }
      i += n;
    }
  }
  
  RenderCall render_call_[NUM_ALGORITHMS][num_operators];
  static const uint8_t opcodes_[NUM_ALGORITHMS][num_operators];
  static const RendererSpecs renderers_[];
  
  DISALLOW_COPY_AND_ASSIGN(Algorithms);
};

/* static */
template<> const uint8_t Algorithms<4>::opcodes_[][4];  // From DX100

/* static */
template<> const Algorithms<4>::RendererSpecs Algorithms<4>::renderers_[];

/* static */
template<> const uint8_t Algorithms<6>::opcodes_[][6];  // From DX7

/* static */
template<> const Algorithms<6>::RendererSpecs Algorithms<6>::renderers_[];

}  // namespace fm

}  // namespace legion

// FM Algorithms and how to render them.


namespace legion {

namespace fm {

#define MOD(n) (n << 4)
#define ADD(n) (n | Algorithms<4>::ADDITIVE_FLAG)
#define OUT(n) n
#define FB_SRC Algorithms<4>::FEEDBACK_SOURCE_FLAG
#define FB_DST MOD(3)
#define FB FB_SRC | FB_DST

// Syntactic sugar
#define NO_MOD MOD(0)
  
// This can be replaced by OUT(0) for code that does not mix into the output buffer.
#define OUTPUT ADD(0)
  
/* static */
template<>
inline const uint8_t Algorithms<4>::opcodes_[8][4] = {
  {
    // Algorithm 1: 4 -> 3 -> 2 -> 1
    FB | OUT(1),
    MOD(1) | OUT(1),
    MOD(1) | OUT(1),
    MOD(1) | OUTPUT
  },
  {
    // Algorithm 2: 4 + 3 -> 2 -> 1
    FB | OUT(1),
    ADD(1),
    MOD(1) | OUT(1),
    MOD(1) | OUTPUT
  },
  {
    // Algorithm 3: 4 + (3 -> 2) -> 1
    FB | OUT(1),
    OUT(2),
    MOD(2) | ADD(1),
    MOD(1) | OUTPUT
  },
  {
    // Algorithm 4: (4 -> 3) + 2 -> 1
    FB | OUT(1),
    MOD(1) | OUT(1),
    ADD(1),
    MOD(1) | OUTPUT
  },
  {
    // Algorithm 5: (4 -> 3) + (2 -> 1)
    FB | OUT(1),
    MOD(1) | OUTPUT,
    OUT(1),
    MOD(1) | ADD(0)
  },
  {
    // Algorithm 6: (4 -> 3) + (4 -> 2) + (4 -> 1)
    FB | OUT(1),
    MOD(1) | OUTPUT,
    MOD(1) | ADD(0),
    MOD(1) | ADD(0)
  },
  {
    // Algorithm 7: (4 -> 3) + 2 + 1
    FB | OUT(1),
    MOD(1) | OUTPUT,
    ADD(0),
    ADD(0)
  },
  {
    // Algorithm 8: 4 + 3 + 2 + 1
    FB | OUTPUT,
    ADD(0),
    ADD(0),
    ADD(0)
  }
};

/* static */
template<>
inline const uint8_t Algorithms<6>::opcodes_[32][6] = {
  {
     // Algorithm 1
     FB | OUT(1),               // Op 6
     MOD(1) | OUT(1),           // Op 5
     MOD(1) | OUT(1),           // Op 4
     MOD(1) | OUTPUT,           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 2
     NO_MOD | OUT(1),           // Op 6
     MOD(1) | OUT(1),           // Op 5
     MOD(1) | OUT(1),           // Op 4
     MOD(1) | OUTPUT,           // Op 3
     FB | OUT(1),               // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 3
     FB | OUT(1),               // Op 6
     MOD(1) | OUT(1),           // Op 5
     MOD(1) | OUTPUT,           // Op 4
     NO_MOD | OUT(1),           // Op 3
     MOD(1) | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 4
     FB_DST | NO_MOD | OUT(1),  // Op 6
     MOD(1) | OUT(1),           // Op 5
     FB_SRC | MOD(1) | OUTPUT,  // Op 4
     NO_MOD | OUT(1),           // Op 3
     MOD(1) | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 5
     FB | OUT(1),               // Op 6
     MOD(1) | OUTPUT,           // Op 5
     NO_MOD | OUT(1),           // Op 4
     MOD(1) | ADD(0),           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 6
     FB_DST | NO_MOD | OUT(1),  // Op 6
     FB_SRC | MOD(1) | OUTPUT,  // Op 5
     NO_MOD | OUT(1),           // Op 4
     MOD(1) | ADD(0),           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 7
     FB | OUT(1),               // Op 6
     MOD(1) | OUT(1),           // Op 5
     NO_MOD | ADD(1),           // Op 4
     MOD(1) | OUTPUT,           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 8
     NO_MOD | OUT(1),           // Op 6
     MOD(1) | OUT(1),           // Op 5
     FB | ADD(1),               // Op 4
     MOD(1) | OUTPUT,           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 9
     NO_MOD | OUT(1),           // Op 6
     MOD(1) | OUT(1),           // Op 5
     NO_MOD | ADD(1),           // Op 4
     MOD(1) | OUTPUT,           // Op 3
     FB | OUT(1),               // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 10
     NO_MOD | OUT(1),           // Op 6
     NO_MOD | ADD(1),           // Op 5
     MOD(1) | OUTPUT,           // Op 4
     FB | OUT(1),               // Op 3
     MOD(1) | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 11
     FB | OUT(1),               // Op 6
     NO_MOD | ADD(1),           // Op 5
     MOD(1) | OUTPUT,           // Op 4
     NO_MOD | OUT(1),           // Op 3
     MOD(1) | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 12
     NO_MOD | OUT(1),           // Op 6
     NO_MOD | ADD(1),           // Op 5
     NO_MOD | ADD(1),           // Op 4
     MOD(1) | OUTPUT,           // Op 3
     FB | OUT(1),               // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 13
     FB | OUT(1),               // Op 6
     NO_MOD | ADD(1),           // Op 5
     NO_MOD | ADD(1),           // Op 4
     MOD(1) | OUTPUT,           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 14
     FB | OUT(1),               // Op 6
     NO_MOD | ADD(1),           // Op 5
     MOD(1) | OUT(1),           // Op 4
     MOD(1) | OUTPUT,           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 15
     NO_MOD | OUT(1),           // Op 6
     NO_MOD | ADD(1),           // Op 5
     MOD(1) | OUT(1),           // Op 4
     MOD(1) | OUTPUT,           // Op 3
     FB | OUT(1),               // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 16
     FB | OUT(1),               // Op 6
     MOD(1) | OUT(1),           // Op 5
     NO_MOD | OUT(2),           // Op 4
     MOD(2) | ADD(1),           // Op 3
     NO_MOD | ADD(1),           // Op 2
     MOD(1) | OUTPUT            // Op 1
  },
  {
     // Algorithm 17
     NO_MOD | OUT(1),           // Op 6
     MOD(1) | OUT(1),           // Op 5
     NO_MOD | OUT(2),           // Op 4
     MOD(2) | ADD(1),           // Op 3
     FB | ADD(1),               // Op 2
     MOD(1) | OUTPUT            // Op 1
  },
  {
     // Algorithm 18
     NO_MOD | OUT(1),           // Op 6
     MOD(1) | OUT(1),           // Op 5
     MOD(1) | OUT(1),           // Op 4
     FB | ADD(1),               // Op 3
     NO_MOD | ADD(1),           // Op 2
     MOD(1) | OUTPUT            // Op 1
  },
  {
     // Algorithm 19
     FB | OUT(1),               // Op 6
     MOD(1) | OUTPUT,           // Op 5
     MOD(1) | ADD(0),           // Op 4
     NO_MOD | OUT(1),           // Op 3
     MOD(1) | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 20
     NO_MOD | OUT(1),           // Op 6
     NO_MOD | ADD(1),           // Op 5
     MOD(1) | OUTPUT,           // Op 4
     FB | OUT(1),               // Op 3
     MOD(1) | ADD(0),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 21
     NO_MOD | OUT(1),           // Op 6
     MOD(1) | OUTPUT,           // Op 5
     MOD(1) | ADD(0),           // Op 4
     FB | OUT(1),               // Op 3
     MOD(1) | ADD(0),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 22
     FB | OUT(1),               // Op 6
     MOD(1) | OUTPUT,           // Op 5
     MOD(1) | ADD(0),           // Op 4
     MOD(1) | ADD(0),           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 23
     FB | OUT(1),               // Op 6
     MOD(1) | OUTPUT,           // Op 5
     MOD(1) | ADD(0),           // Op 4
     NO_MOD | OUT(1),           // Op 3
     MOD(1) | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  },
  {
     // Algorithm 24
     FB | OUT(1),               // Op 6
     MOD(1) | OUTPUT,           // Op 5
     MOD(1) | ADD(0),           // Op 4
     MOD(1) | ADD(0),           // Op 3
     NO_MOD | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  },
  {
     // Algorithm 25
     FB | OUT(1),               // Op 6
     MOD(1) | OUTPUT,           // Op 5
     MOD(1) | ADD(0),           // Op 4
     NO_MOD | ADD(0),           // Op 3
     NO_MOD | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  },
  {
     // Algorithm 26
     FB | OUT(1),               // Op 6
     NO_MOD | ADD(1),           // Op 5
     MOD(1) | OUTPUT,           // Op 4
     NO_MOD | OUT(1),           // Op 3
     MOD(1) | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  },
  {
     // Algorithm 27
     NO_MOD | OUT(1),           // Op 6
     NO_MOD | ADD(1),           // Op 5
     MOD(1) | OUTPUT,           // Op 4
     FB | OUT(1),               // Op 3
     MOD(1) | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  },
  {
     // Algorithm 28
     NO_MOD | OUTPUT,           // Op 6
     FB | OUT(1),               // Op 5
     MOD(1) | OUT(1),           // Op 4
     MOD(1) | ADD(0),           // Op 3
     NO_MOD | OUT(1),           // Op 2
     MOD(1) | ADD(0)            // Op 1
  },
  {
     // Algorithm 29
     FB | OUT(1),               // Op 6
     MOD(1) | OUTPUT,           // Op 5
     NO_MOD | OUT(1),           // Op 4
     MOD(1) | ADD(0),           // Op 3
     NO_MOD | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  },
  {
     // Algorithm 30
     NO_MOD | OUTPUT,           // Op 6
     FB | OUT(1),               // Op 5
     MOD(1) | OUT(1),           // Op 4
     MOD(1) | ADD(0),           // Op 3
     NO_MOD | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  },
  {
     // Algorithm 31
     FB | OUT(1),               // Op 6
     MOD(1) | OUTPUT,           // Op 5
     NO_MOD | ADD(0),           // Op 4
     NO_MOD | ADD(0),           // Op 3
     NO_MOD | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  },
  {
     // Algorithm 32
     FB | OUTPUT,               // Op 6
     NO_MOD | ADD(0),           // Op 5
     NO_MOD | ADD(0),           // Op 4
     NO_MOD | ADD(0),           // Op 3
     NO_MOD | ADD(0),           // Op 2
     NO_MOD | ADD(0)            // Op 1
  }
};

#define INSTANTIATE_RENDERER(n, m, a) { n, m, a, &RenderOperators<n, m, a> }

/* static */
template<>
inline const Algorithms<4>::RendererSpecs Algorithms<4>::renderers_[] = {
  // Core
  INSTANTIATE_RENDERER(1, -2, false),
  INSTANTIATE_RENDERER(1, -2, true),
  INSTANTIATE_RENDERER(1, -1, false),
  INSTANTIATE_RENDERER(1, -1, true),
  INSTANTIATE_RENDERER(1,  0, false),
  INSTANTIATE_RENDERER(1,  0, true),
  
  // Optimized
  /*INSTANTIATE_RENDERER(4, -1, true),
  INSTANTIATE_RENDERER(4,  0, true),
  INSTANTIATE_RENDERER(2, -1, true),
  INSTANTIATE_RENDERER(2,  0, false),
  INSTANTIATE_RENDERER(2,  0, true),*/

  { 0, 0, 0, NULL}
};

/* static */
template<>
inline const Algorithms<6>::RendererSpecs Algorithms<6>::renderers_[] = {
  // Core
  INSTANTIATE_RENDERER(1, -2, false),
  INSTANTIATE_RENDERER(1, -2, true),
  INSTANTIATE_RENDERER(1, -1, false),
  INSTANTIATE_RENDERER(1, -1, true),
  INSTANTIATE_RENDERER(1,  0, false),
  INSTANTIATE_RENDERER(1,  0, true),
  
  // Pesky feedback loops spanning several operators
  INSTANTIATE_RENDERER(3,  2, true),
  INSTANTIATE_RENDERER(2,  1, true),

  // Optimized
  /*INSTANTIATE_RENDERER(4, -1, true),
  INSTANTIATE_RENDERER(4,  0, true),
  INSTANTIATE_RENDERER(3, -1, false),
  INSTANTIATE_RENDERER(3, -1, true),
  INSTANTIATE_RENDERER(3,  0, true),
  INSTANTIATE_RENDERER(2, -2, true),
  INSTANTIATE_RENDERER(2, -1, false),
  INSTANTIATE_RENDERER(2, -1, true),
  INSTANTIATE_RENDERER(2,  0, false),
  INSTANTIATE_RENDERER(2,  0, true),*/

  { 0, 0, 0, NULL}
};

}  // namespace fm
  
}  // namespace legion
