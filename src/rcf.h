#ifndef RCF_H
#define RCF_H

#pragma once

#include <vector>
#include <cstdint>
#include <random>
#include <cstring>

/**
 * @brief Fixed-precision 64-bit integer r-CF chaotic PRNG.
 *
 * Implements the r-CF recurrence in native 64-bit unsigned integer arithmetic,
 * guaranteeing deterministic cross-platform trajectories without floating-point drift.
 *
 * In addition to the primary Weyl-injected and singularity-guarded generator
 * verified under TestU01 (BigCrush) and PractRand, this class exposes the raw,
 * unguarded integer transition map to support trajectory survival and orbit-length
 * analyses.
 */
class RCFPRNG {

public: 
     
    // Fixed-precision scaling constants
    const uint64_t A = 0x243F6A8885A308D3ULL; // Fractional part of pi
    const uint64_t B = 0xB7E151628AED2A6BULL; // Fractional part of Euler's number
    const uint64_t C = 0x9E3779B97F4A7C15ULL; // Fractional part of the golden ratio
    
    uint64_t x0;
    uint64_t x1;
    uint64_t weyl;
    
    // The internal deterministic engine must persist across calls
    std::mt19937_64 backup_engine;     

    RCFPRNG() : x0(0), x1(0), weyl(0) {}
    
    /**
     * @brief Seeds the generator and derives its initial 64-bit state variables.
     *
     * Uses the provided 64-bit seed to initialize the internal seeding engine
     * and populate the starting trajectory state pair (x0, x1) and Weyl offset.
     *
     * @param trajectory_seed 64-bit unsigned integer seed used to initialize the state.
     */
    void seed_rcf(uint64_t trajectory_seed) {
 
        // 1. Initialize with a deterministic master seed
        backup_engine.seed(trajectory_seed);
        
        // 2. Populate initial values
        x0 = backup_engine();
        x1 = backup_engine();
        weyl = backup_engine();
    }
    
    /**
     * @brief Unmodified 64-bit integer chaotic map (raw baseline).
     *
     * Evaluates a single step of the raw, unguarded 64-bit integer second-order r-CF
     * recurrence without Weyl-sequence injection or singularity recovery. Intended for
     * trajectory survival, basin-of-attraction, and orbit-length analyses.
     *
     * @return uint64_t Next raw 64-bit state value produced by the map.
     */ 
    uint64_t rcfi64_raw() {

        // --- FIXED-PRECISION, SECOND-ORDER r-CF DYNAMICS ---
        // Numerator = A * 2^64 + (B - A) * x0
        unsigned __int128 numerator = (static_cast<unsigned __int128>(A) << 64) + 
                                      (static_cast<unsigned __int128>(B - A) * x0);
        
        // Find the integer remainder of the inverted fraction: (Numerator % x1)
        uint64_t remainder = static_cast<uint64_t>(numerator % x1);
        
        // Scale the remainder back up to 2^64 to extract the mathematical fractional part
        unsigned __int128 fractional_part = (static_cast<unsigned __int128>(remainder) << 64) / x1;

        uint64_t next_state = static_cast<uint64_t>(fractional_part);
        
        x0 = x1;
        x1 = next_state;

        return next_state;
    }
        
    /**
     * @brief Production 64-bit integer PRNG stream generator.
     *
     * Guards against zero-state singularities via backup engine recovery,
     * advances the core 64-bit chaotic transition map (rcfi64_raw()), and applies
     * modulo-2^64 Weyl-sequence injection to guarantee a minimum period and
     * eliminate short cycles.
     *
     * @return uint64_t An unsigned 64-bit integer uniformly distributed on [0, 2^64 - 1].
     */
    uint64_t rcfi64() {
    	
        // Singularity fallback routine
        while (x1 == 0) {
            x1 = backup_engine();
        }  
		       
        uint64_t next_output = rcfi64_raw();       

        // Inject current element of Weyl sequence
        next_output = next_output + weyl;
        
        weyl = weyl + C;

        return next_output;
    }

    /**
     * @brief Production 32-bit integer PRNG stream generator.
     *
     * Extracts the most significant (upper) 32 bits from rcfi64(), capturing
     * full carry propagation from the 64-bit Weyl-sequence addition for use
     * with 32-bit statistical test harnesses (e.g., TestU01, PractRand stdin32).
     *
     * @return uint32_t An unsigned 32-bit integer uniformly distributed on [0, 2^32 - 1].
     */
    uint32_t rcfi32() {
        return static_cast<uint32_t>(rcfi64() >> 32);
    }

    /**
     * @brief Uniform double-precision representation on (0, 1).
     *
     * Constructs a 52-bit dyadic floating-point value directly from the upper
     * bits of rcfi64() via IEEE-754 exponent bit-overlay, clamping exact zero
     * to the minimum positive grid step (2^-52) to guarantee strict (0, 1) bounds.
     *
     * @return double A double-precision float uniformly distributed on (0, 1).
     */
    double rcfd() {
        // 1. Advance the 64-bit production PRNG engine
        uint64_t full_chaos = rcfi64();

        // 2. Isolate the highest-entropy top 52 bits for the double's mantissa
        uint64_t mantissa = full_chaos >> 12;

        // 3. Bit-overlay the mantissa directly into a fixed 1.0 exponent frame [1.0, 2.0)
        uint64_t double_bits = mantissa | 0x3FF0000000000000ULL;

        // 4. Safely translate the memory bytes into a double to bypass strict-aliasing
        double val;
        std::memcpy(&val, &double_bits, sizeof(val));

        // 5. Shift [1.0, 2.0) down to [0.0, 1.0)
        double final_decimal = val - 1.0;

        // Boundary Protection: Map exact 0.0 (1 in 2^52 probability) to 2^-52 for open (0, 1)
        if (final_decimal == 0.0) {
            return 0x1.0p-52;
        }

        return final_decimal;
    }
    
};

#endif // RCF_H
