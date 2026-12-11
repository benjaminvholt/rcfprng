#ifndef RCF_PRELIM_H
#define RCF_PRELIM_H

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
 * @class RCFPRNG_PRE
 * @brief Preliminary first-order floating-point baseline of the r-CF map.
 *
 * Computes double-precision trajectories of the first-order map x_{t+1} = G(x_t / r)
 * on [0, 1) before scaling outputs to 32-bit unsigned integers. Used in preliminary
 * screening under Dieharder, TestU01 (SmallCrush), and PractRand prior to introducing
 * the second-order extension.
 */
class RCFPRNG_PRE {

public:	
	 
	const double A = 1000;
	const double B = 10000;    
    
	double x;
	double r;

	std::mt19937_64 backup_engine; 
	std::uniform_real_distribution<double> dist{0.0, 1.0};

    /**
     * @brief Default constructor that zero-initializes internal state variables.
     *
     * Initializes the variables x and r to 0.0
     * prior to explicit seeding via seed_rcf().
     */
	RCFPRNG_PRE() : x(0), r(0) {}
   
    /**
     * @brief Seeds the generator with an initial state and scaling parameter.
     *
     * Initializes the internal 64-bit engine (`std::mt19937_64`) and draws
     * the starting state x uniformly on (0, 1) and parameter r uniformly on (A, B).
     *
     * @param trajectory_seed 64-bit unsigned integer seed used to initialize the state.
     */   
    void seed_rcf(uint64_t trajectory_seed) {
		    	
		backup_engine.seed(trajectory_seed);
    	x = dist(backup_engine);   
    	r = dist(backup_engine);
    	r = A+(B-A)*r;   
    }
   
    /**
     * @brief The Gauss continued-fraction map.
     *
     * Evaluates G(x) = 1/x - floor(1/x) in extended precision (long double)
     * to preserve continuous map dynamics.
     *
     * @param x Input value evaluated in extended floating-point precision.
     * @return double Fractional part of 1/x in [0, 1).
     */   
    double G(long double x){	
    
       	x=1/x-floor(1/x);
     	
        return x;
	}    

    /**
     * @brief First-order chaotic decimal map (preliminary baseline).
     *
     * Evaluates a single step of the unguarded first-order recurrence x_{t+1} = G(x_t / r)
     * without Weyl-sequence injection, boundary clamping, or singularity recovery.
     *
     * @return double Next raw state value produced by the map.
     */ 
    double rcf() {
    	
       // --- FLOATING-POINT r-CF MAP ---
       x = G(x/r);    
       
       return x;
    }
       
    /**
     * @brief Raw 32-bit integer stream generator (preliminary baseline).
     *
     * Multiplies the unguarded double-precision output from rcf() by 2^32
     * and converts it to a 32-bit unsigned integer via direct truncation.
     *
     * @return uint32_t Scaled 32-bit unsigned integer from the first-order map.
     */
    uint32_t rcf32() {
        return static_cast<uint32_t>(rcf() * 4294967296.0);
    } 

};

#if (defined(__GNUC__) || defined(__GNUG__)) && !defined(__clang__)
    #pragma GCC pop_options
#endif

#endif // RCF_PRELIM_H
