// The vector unit's part of COUNT and SETUP, continued: box, area, edges, planes,
// the lanes' flags and records, and their copies out of the window.
#pragma once

#include "vector.hpp"

namespace setup_k {

    namespace setup_pass {

        // Box of `coordinate` (0: x, 1: y) to words kRawX0 + 2 c, kRawX1 + 2 c:
        // ceil(lo - 0.5) in [0, size], floor(hi - 0.5) in [-1, size - 1].
        inline void box(uint32_t coordinate, uint32_t size_bits, uint32_t last_bits) {
            load(L0, kSlotScreen + coordinate);
            load(L1, kSlotScreen + 3 + coordinate);
            load(L2, kSlotScreen + 6 + coordinate);
            order_pair(L1, L0);
            order_pair(L2, L0);
            order_pair(L1, L2);
            immediate(L7, 0x3F000000);  // 0.5
            sub(L0, L7, L0);
            sub(L1, L7, L2);
            round_box(
                0xBF000000, size_bits, true, kSlotRecords + kRawX0 + 2 * coordinate
            );
            TT_SFPMOV(0, L2, L0, 0);
            round_box(
                0xBF800000, last_bits, false, kSlotRecords + kRawX1 + 2 * coordinate
            );
        }

        // The doubled area, raw to kRawArea; corners 1 and 2 swapped where it is
        // negative (their screen numbers and colours), the area then made positive.
        inline void area_and_order() {
            load(L0, kSlotScreen + 3);
            load(L1, kSlotScreen);
            sub(L0, L1, L2);  // x1 - x0
            load(L0, kSlotScreen + 7);
            load(L3, kSlotScreen + 1);
            sub(L0, L3, L4);  // y2 - y0
            mul(L2, L4, L2);
            load(L0, kSlotScreen + 6);
            sub(L0, L1, L4);  // x2 - x0
            load(L0, kSlotScreen + 4);
            sub(L0, L3, L5);  // y1 - y0
            mul(L4, L5, L4);
            sub(L2, L4, L2);
            store(L2, kSlotRecords + kRawArea);
            TTI_SFPNOP;
            TTI_SFPPUSHC(0, 0, 0, 0);
            TTI_SFPSETCC(0, L2, 0, kLt0);
            for (uint32_t j = 0; j < 3; ++j) {
                load(L0, kSlotScreen + 3 + j);
                load(L1, kSlotScreen + 6 + j);
                store(L1, kSlotScreen + 3 + j);
                store(L0, kSlotScreen + 6 + j);
                load(L0, kSlotColour + 3 + j);
                load(L1, kSlotColour + 6 + j);
                store(L1, kSlotColour + 3 + j);
                store(L0, kSlotColour + 6 + j);
            }
            neg(L2, L2);
            TTI_SFPPOPC(0, 0, 0, 0);
            store(L2, kSlotArea);
        }

        // Edge `edge` between corners p and q: a = y_p - y_q, b = x_q - x_p, c = -(a
        // x_p + b y_p), to record words k, 3 + k, 6 + k.
        inline void edges() {
            constexpr uint32_t pq[3][2] = {{1, 2}, {2, 0}, {0, 1}};
            for (uint32_t edge = 0; edge < 3; ++edge) {
                const uint32_t p = kSlotScreen + 3 * pq[edge][0];
                const uint32_t q = kSlotScreen + 3 * pq[edge][1];
                load(L0, p);
                load(L1, p + 1);
                load(L2, q);
                load(L3, q + 1);
                sub(L1, L3, L4);  // a
                sub(L2, L0, L5);  // b
                store(L4, kSlotRecords + edge);
                store(L5, kSlotRecords + 3 + edge);
                mul(L4, L0, L4);
                mul(L5, L1, L5);
                add(L4, L5, L4);
                TTI_SFPNOP;
                neg(L4, L4);
                store(L4, kSlotRecords + 6 + edge);
            }
        }

        // Per-corner values in slots first_slot + {0, 1, 2} x step: for each of a, b,
        // c,
        // ((c0 v0 + c1 v1) + c2 v2) / area to record word first_word + coefficient.
        inline void plane(uint32_t first_slot, uint32_t step, uint32_t first_word) {
            for (uint32_t coefficient = 0; coefficient < 3; ++coefficient) {
                load(L0, kSlotRecords + 3 * coefficient);
                load(L1, first_slot);
                mul(L0, L1, L2);
                load(L0, kSlotRecords + 3 * coefficient + 1);
                load(L1, first_slot + step);
                mul(L0, L1, L3);
                add(L2, L3, L2);
                load(L0, kSlotRecords + 3 * coefficient + 2);
                load(L1, first_slot + 2 * step);
                mul(L0, L1, L3);
                add(L2, L3, L2);
                load(L4, kSlotInverseArea);
                mul(L2, L4, L2);
                store(L2, kSlotRecords + first_word + coefficient);
            }
        }

        // The 1/z plane of the corners' own camera-space plane to record words 12 to
        // 14 (prism_reference.raster.setup depth_planes): e1 = v1 - v0 (L0 to L2), e2 =
        // v2 - v0 (L3 to L5), n = e1 x e2, d = n . v0, t = 1 / d (the sign of d times 1
        // / |d|; 0 where d is 0), u = t / f; a = n0 u, b = -(n1 u), c = n2 t - (a cx +
        // b cy).
        inline void depth_plane() {
            constexpr uint32_t n = kSlotRecords + 12;
            for (uint32_t i = 0; i < 3; ++i) {
                load(L7, kSlotCameraSpace + i);
                load(L0 + i, kSlotCameraSpace + 3 + i);
                sub(L0 + i, L7, L0 + i);
                load(L3 + i, kSlotCameraSpace + 6 + i);
                sub(L3 + i, L7, L3 + i);
            }
            for (uint32_t i = 0; i < 3; ++i) {
                mul(L0 + (i + 1) % 3, L3 + (i + 2) % 3, L6);
                mul(L0 + (i + 2) % 3, L3 + (i + 1) % 3, L7);
                sub(L6, L7, L6);
                store(L6, n + i);
            }
            for (uint32_t i = 0; i < 3; ++i) {
                load(L1, n + i);
                load(L2, kSlotCameraSpace + i);
                mul(L1, L2, i == 0 ? L0 : L3);
                if (i != 0) {
                    add(L0, L3, L0);
                }
            }
            TTI_SFPNOP;
            TTI_SFPABS(0, L0, L6, kFloatAbs);
            TTI_SFPNOP;
            recip(L6, L1, L2, L3, L4, L5);
            TTI_SFPNOP;
            TTI_SFPPUSHC(0, 0, 0, 0);
            TT_SFPSETCC(0, L0, 0, kLt0);
            neg(L1, L1);
            TTI_SFPPOPC(0, 0, 0, 0);
            TTI_SFPPUSHC(0, 0, 0, 0);
            TT_SFPSETCC(0, L6, 0, kEq0);
            TT_SFPMOV(0, ZERO, L1, 0);
            TTI_SFPPOPC(0, 0, 0, 0);
            load(L0, kSlotCamera + 12);
            recip(L0, L2, L3, L4, L5, L6);
            TTI_SFPNOP;
            mul(L1, L2, L2);
            load(L0, n);
            mul(L0, L2, L3);
            load(L0, n + 1);
            mul(L0, L2, L4);
            TTI_SFPNOP;
            neg(L4, L4);
            load(L0, n + 2);
            mul(L0, L1, L5);
            load(L0, kSlotCamera + 13);
            mul(L3, L0, L6);
            load(L0, kSlotCamera + 14);
            mul(L4, L0, L7);
            add(L6, L7, L6);
            sub(L5, L6, L5);
            store(L3, n);
            store(L4, n + 1);
            store(L5, n + 2);
        }

        // The float32 bits of an integer n in [1, 2^24).
        inline uint32_t float_bits(uint32_t n) {
            const uint32_t exponent = 31 - __builtin_clz(n);
            return (127 + exponent) << 23 | (n << (23 - exponent) & 0x7FFFFF);
        }

        // A block's screen, area, box (in `grid`'s padded frame), distances, `planes`
        // edges and planes (1/z's from the corners' camera-space plane); `weighted`
        // (shaded) first multiplies corner values by 1/z.
        inline void triangles(
            bool planes, Grid grid = {kGridDefault, kGridDefault}, bool weighted = false
        ) {
            screen();
            area_and_order();
            const uint32_t width = 32 * grid.across, height = 32 * grid.down;
            box(0, float_bits(width), float_bits(width - 1));  // 1024, 1023 by default
            box(1, float_bits(height), float_bits(height - 1));
            for (uint32_t corner = 0; corner < 3; ++corner) {
                load(L0, kSlotCameraSpace + 3 * corner + 2);
                store(L0, kSlotRecords + kRawZ + corner);
            }
            if (!planes) {
                return;
            }
            edges();
            load(L0, kSlotArea);
            recip(L0, L1, L2, L3, L4, L5);
            store(L1, kSlotInverseArea);
            depth_plane();
            if (weighted) {
                for (uint32_t corner = 0; corner < 3; ++corner) {
                    load(L1, kSlotScreen + 3 * corner + 2);
                    for (uint32_t channel = 0; channel < 3; ++channel) {
                        load(L0, kSlotColour + 3 * corner + channel);
                        mul(L0, L1, L0);
                        store(L0, kSlotColour + 3 * corner + channel);
                    }
                }
            }
            for (uint32_t channel = 0; channel < 3; ++channel) {
                plane(kSlotColour + channel, 3, 15 + 3 * channel);
            }
        }

        // The integer n of a box word 1.5 x 2^23 + n into `integer` (L4 holds the
        // magic).
        inline void box_integer(uint32_t raw, uint32_t integer) {
            TT_SFPMOV(0, L4, integer, 0);
            TT_SFPIADD(0, raw, integer, kIaddSubtract | kCcNone);
        }

        // float16 bits of the integer n in [0, 2048) whose float32 is in `number` (L5
        // holds 0x1C000): (bits >> 13) - 0x1C000, and 0 for n = 0.
        inline void half_of(uint32_t number, uint32_t work) {
            TTI_SFPNOP;  // number may come from a multiply-add; SFPSHFT reads VD unseen
            TT_SFPMOV(0, number, work, 0);
            TT_SFPGT(0, ZERO, work, kSetVd);  // n > 0
            TT_SFPSHFT((-13) & 0xFFF, 0, number, kShiftImmediate);
            TT_SFPMOV(0, L5, L6, 0);
            TT_SFPIADD(0, number, L6, kIaddSubtract | kCcNone);
            TT_SFPAND(0, work, L6, 0);
        }

        // The least of the corners' screen 1/z times kHeldLeast and the most times
        // kHeldMost (raster.h), to the slots `least` and `most`.
        inline void corner_depths(uint32_t least, uint32_t most) {
            load(L0, kSlotScreen + 2);
            load(L1, kSlotScreen + 5);
            load(L2, kSlotScreen + 8);
            order_pair(L1, L0);
            order_pair(L2, L0);
            order_pair(L2, L1);
            TTI_SFPNOP;
            immediate(L3, fill_k::kHeldLeast);
            mul(L0, L3, L0);
            immediate(L3, fill_k::kHeldMost);
            mul(L2, L3, L2);
            store(L0, least);
            store(L2, most);
        }

        // Per lane: kept and crossing flags, box as integers and float16 columns; with
        // `records` the thresholds, triangle word (first_word + lane), word 30 as 0 and
        // the corners' least and most 1/z (raster.h kRecWLeast, kRecWMost).
        inline void finish_lanes(bool records, uint32_t first_word, bool weighted) {
            // beyond the near distance, per corner (float order, near > 0)
            load(L7, kSlotCamera + 15);
            load(L0, kSlotRecords + kRawZ);
            TT_SFPGT(0, L7, L0, kSetVd);
            load(L1, kSlotRecords + kRawZ + 1);
            TT_SFPGT(0, L7, L1, kSetVd);
            load(L2, kSlotRecords + kRawZ + 2);
            TT_SFPGT(0, L7, L2, kSetVd);
            TT_SFPMOV(0, L0, L3, 0);
            TT_SFPAND(0, L1, L3, 0);
            TT_SFPAND(0, L2, L3, 0);  // L3: every corner beyond
            TT_SFPOR(0, L1, L0, 0);
            TT_SFPOR(0, L2, L0, 0);
            TT_SFPXOR(0, L3, L0, 0);  // L0: some but not all beyond (crossing)
            immediate(L6, 0x7FFFFFFF);
            load(L1, kSlotRecords + kRawArea);
            TT_SFPAND(0, L6, L1, 0);
            TT_SFPGT(0, ZERO, L1, kSetVd);  // a non-zero area
            TT_SFPAND(0, L1, L3, 0);
            load(L1, kSlotRecords + kRawX0);
            load(L2, kSlotRecords + kRawX1);
            TT_SFPLE(0, L2, L1, kSetVd);  // x0 <= x1 (box words ordered as numbers)
            TT_SFPAND(0, L1, L3, 0);
            load(L1, kSlotRecords + kRawY0);
            load(L2, kSlotRecords + kRawY1);
            TT_SFPLE(0, L2, L1, kSetVd);
            TT_SFPAND(0, L1, L3, 0);
            TT_SFPSHFT((-31) & 0xFFF, 0, L3, kShiftImmediate);  // kept: 1
            TT_SFPSHFT((-31) & 0xFFF, 0, L0, kShiftImmediate);
            TT_SFPSHFT(1, 0, L0, kShiftImmediate);  // crossing: 2
            TT_SFPOR(0, L0, L3, 0);
            store(L3, kSlotFlags);
            // the box: rows as integers in place, columns as integers aside
            immediate(L4, kMagic);
            load(L0, kSlotRecords + kRawY0);
            box_integer(L0, L1);
            store(L1, kSlotRecords + kRawY0);
            load(L0, kSlotRecords + kRawY1);
            box_integer(L0, L1);
            store(L1, kSlotRecords + kRawY1);
            load(L0, kSlotRecords + kRawX0);
            box_integer(L0, L1);
            store(L1, kSlotFirstColumn);
            load(L2, kSlotRecords + kRawX1);
            box_integer(L2, L3);
            store(L3, kSlotLastColumn);
            if (!records) {
                return;
            }
#ifdef RASTER_WIDE
            // columns x0 and x1 + 1 as float32 (wide, grid.h; L0: x0's word, L2: x1's)
            sub(L0, L4, L0);
            store(L0, kSlotRecords + kRawX0);
            add(L2, ONE, L2);
            sub(L2, L4, L2);
            store(L2, kSlotRecords + kRawX1);
#else
            // columns x0 and x1 + 1 as float16 (L0: x0's word, L2: x1's word)
            immediate(L5, 0x1C000);
            sub(L0, L4, L0);
            half_of(L0, L1);
            store(L6, kSlotRecords + kRawX0);
            add(L2, ONE, L2);
            sub(L2, L4, L2);
            half_of(L2, L1);
            store(L6, kSlotRecords + kRawX1);
#endif
            // top-left thresholds: a > 0, or a = +-0 and b > 0
            immediate(L7, 0x80000001);
            immediate(L6, 0x7FFFFFFF);
            for (uint32_t corner = 0; corner < 3; ++corner) {
                load(L0, kSlotRecords + corner);
                load(L1, kSlotRecords + 3 + corner);
                TT_SFPMOV(0, L0, L2, 0);
                TT_SFPGT(0, ZERO, L2, kSetVd);  // a > +0
                TT_SFPAND(0, L6, L0, 0);
                TT_SFPLE(0, ZERO, L0, kSetVd);  // |a| <= +0: a is a zero
                TT_SFPGT(0, ZERO, L1, kSetVd);  // b > +0
                TT_SFPAND(0, L1, L0, 0);
                TT_SFPOR(0, L2, L0, 0);
                TT_SFPAND(0, L7, L0, 0);
                store(L0, kSlotRecords + 9 + corner);
            }
            // word 30: 0, weighted kShadeUvSign where the corners were reversed (the
            // raw area's sign); the triangle word (first_word + lane, as integers)
            // over the raw area, then words 29 and 31
            if (weighted) {
                load(L0, kSlotRecords + kRawArea);
                TT_SFPSHFT((-31) & 0xFFF, 0, L0, kShiftImmediate);
                TT_SFPSHFT(kShadeUvSignShift, 0, L0, kShiftImmediate);
            } else {
                TT_SFPMOV(0, ZERO, L0, 0);
            }
            store(L0, kSlotRecords + kRecShadeWord);
            load(L0, kSlotLaneNumber);
            immediate(L1, first_word);
            TT_SFPIADD(0, L0, L1, kCcNone);
            store(L1, kSlotRecords + 28);
            corner_depths(
                kSlotRecords + fill_k::kRecWLeast, kSlotRecords + fill_k::kRecWMost
            );
        }

        // Slots first_slot (even) on, 2 count of them, as window pairs (slot 2 j + s,
        // lane l at 64 j + 2 l + s): unit-stride copies, about 1 cycle a word
        // against 6.
        inline void pairs_out(uint32_t first_slot, uint32_t count, uint32_t* words) {
            const volatile uint32_t* source = window() + word(first_slot);
#if defined(__riscv_vector)
            const size_t vector_length = __riscv_vsetvl_e32m8(32);
            for (uint32_t i = 0; i < 64 * count; i += 32) {
                __riscv_vse32_v_u32m8(
                    words + i,
                    __riscv_vle32_v_u32m8(
                        const_cast<const uint32_t*>(source + i), vector_length
                    ),
                    vector_length
                );
            }
            asm volatile("" ::: "memory");
#else
            for (uint32_t i = 0; i < 64 * count; ++i) {
                words[i] = source[i];
            }
#endif
        }

        // Lane `lane`'s record (32 words) out of 16 pairs copied by pairs_out, to
        // `record`.
        inline void lane_record(
            const uint32_t* pairs, uint32_t lane, uint32_t* record
        ) {
#if defined(__riscv_vector)
            const size_t vector_length = __riscv_vsetvl_e32m4(16);
            const auto pair_values = (__riscv_vlsseg2e32_v_u32m4x2(
                pairs + 2 * lane, 256, vector_length
            ));
            __riscv_vsseg2e32_v_u32m4x2(record, pair_values, vector_length);
            asm volatile("" ::: "memory");
#else
            for (uint32_t word_index = 0; word_index < 32; ++word_index) {
                record[word_index] = (pairs
                                          [64 * (word_index >> 1) + 2 * lane +
                                           (word_index & 1)]);
            }
#endif
        }

    }  // namespace setup_pass

}  // namespace setup_k
