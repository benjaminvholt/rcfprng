#ifndef RCF_DECIMAL_H
#define RCF_DECIMAL_H

// --- COMPILER SPECIFIC PRECISION GUARDS ---
#if defined(__clang__)
    // Explicitly for Clang (disables FMA contraction; Clang ignores GCC optimize pragmas)
    #pragma clang fp contract(off)

#elif defined(__GNUC__) || defined(__GNUG__)
    // Explicitly for GCC (push_options scopes these strictly to this header)
    #pragma GCC push_options
    #pragma GCC optimize("no-fast-math")
    #pragma GCC optimize("no-associative-math")
    #pragma GCC optimize("no-unsafe-math-optimizations")
    #pragma GCC optimize("fp-contract=off")

#elif defined(_MSC_VER)
    // Explicitly for Microsoft Visual Studio
    #pragma float_control(precise, on)
    #pragma float_control(except, off)
#endif

// --- SYSTEM INCLUDES ---
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <random>

// --- CLASS IMPLEMENTATION ---

// Disable FMA contraction to ensure intermediate rounding occurs after every
// addition and multiplication exactly as written:
//   GCC / Clang: -O3 -ffp-contract=off
//   MSVC:        /O2 /fp:strict
//
// Enforcing #pragma clang fp contract(off) and -ffp-contract=off prevents
// hardware-dependent fused multiply-add instructions from altering intermediate
// rounding, locking the chaotic pseudo-orbit in place across IEEE-754 compliant
// 64-bit architectures (assuming identical standard math library implementations
// if transcendental functions are used).

/**
 * @class RCFPRNG_0
 * @brief Reference floating-point prototype of the r-CF chaotic PRNG.
 *
 * Computes double-precision chaotic trajectories on the half-open interval [0, 1) 
 * before scaling outputs to 32-bit unsigned integers. Serves as the continuous 
 * reference for the fixed-precision integer generator verified under TestU01 (BigCrush)
 * and PractRand.
 */
class RCFPRNG_0 {

public:	
	 
	const double A = 1000;
	const double B = 10000;    
	const double C = 0x1.3c6ef372fe950p-1; // Fractional part of the golden ratio (phi - 1)
    
	double x0;
	double x1;
	double weyl;

	std::mt19937_64 backup_engine; 
	std::uniform_real_distribution<double> dist{0.0, 1.0};

    /**
     * @brief Default constructor that zero-initializes internal state variables.
     *
     * Sets the trajectory coordinates (x0, x1) and Weyl sequence state to 0.0
     * prior to explicit seeding via seed_rcf().
     */
	RCFPRNG_0() : x0(0), x1(0), weyl(0) {}
   
    /**
     * @brief Seeds the generator with initial pseudorandom decimal states.
     *
     * Initializes the internal 64-bit backup engine (`std::mt19937_64`) and
     * sets the starting double-precision trajectory coordinates (x0, x1) and Weyl offset.
     *
     * @param trajectory_seed 64-bit unsigned integer seed used to initialize the state.
     */   
    void seed_rcf(uint64_t trajectory_seed) {
		    	
		backup_engine.seed(trajectory_seed);
    	x0 = dist(backup_engine);
    	x1 = dist(backup_engine);   
    	weyl = dist(backup_engine);  	   
    }
   
    /**
     * @brief The Gauss continued-fraction map.
     *
     * Evaluates G(x) = 1/x - floor(1/x) in extended precision (long double)
     * to preserve continuous map dynamics and prevent statistical degradation.
     *
     * @param x Input value evaluated in extended floating-point precision.
     * @return double Fractional part of 1/x in [0, 1).
     */   
    double G(long double x){	
    
       	x=1/x-floor(1/x);
     	
        return x;
	}    

    /**
     * @brief Unmodified chaotic decimal map (raw baseline).
     *
     * Evaluates a single step of the unguarded double-precision recurrence without
     * Weyl-sequence injection, boundary clamping, or singularity recovery.
     *
     * @return double Next raw state value produced by the map.
     */ 
    double rcfd_raw() {
    	
       // --- FLOATING-POINT r-CF DYNAMICS ---
       double r = A + (B - A) * x0;
       double next_decimal = G(x1/r); 

       x0 = x1;
       x1 = next_decimal;     
   
       return next_decimal;
    }

    /**
     * @brief Stabilized prototype chaotic decimal engine.
     *
     * Advances the double-precision chaotic map with Weyl-sequence injection,
     * singularity recovery, and [0, 1) boundary clamping.
     *
     * @return double A double-precision float uniformly distributed on [0, 1).
     */
    double rcfd() {
    	
        while (x1 <= 0.0 || x1 >= 1.0 || std::isnan(x1)) {
            x1 = dist(backup_engine);
        }

        // --- FLOATING-POINT r-CF DYNAMICS ---
        double r = A + (B - A) * x0;
        double next_decimal = G(x1 / r) + weyl;
        next_decimal = next_decimal - std::floor(next_decimal);

        // Clamp exact 1.0 rounding edge case to 0.0 so uint32_t scaling never overflows
        if (next_decimal >= 1.0) {
            next_decimal = 0.0;
        }

        x0 = x1;
        x1 = next_decimal;

        // Advance Weyl sequence modulo 1
        weyl = weyl + C - std::floor(weyl + C); // Fractional part of the golden ratio

        return next_decimal;
    }
   
    /**
     * @brief Raw 32-bit integer stream generator (unguarded baseline).
     *
     * Multiplies the unguarded double-precision output from rcfd_raw() by 2^32
     * and converts it to a 32-bit unsigned integer via direct truncation.
     *
     * @return uint32_t Scaled 32-bit unsigned integer from the raw map.
     */
    uint32_t rcfi32_raw() {
        return static_cast<uint32_t>(rcfd_raw() * 4294967296.0);
    } 

    /**
     * @brief Stabilized 32-bit integer stream generator (reference prototype).
     *
     * Multiplies the Weyl-injected, boundary-clamped double-precision output
     * from rcfd() by 2^32 and converts it via direct integer truncation.
     *
     * @return uint32_t An unsigned 32-bit integer uniformly distributed on [0, 2^32 - 1].
     */
    uint32_t rcfi32() {
        return static_cast<uint32_t>(rcfd() * 4294967296.0);
    }

};

#if (defined(__GNUC__) || defined(__GNUG__)) && !defined(__clang__)
    #pragma GCC pop_options
#endif

#endif // RCF_DECIMAL_H
