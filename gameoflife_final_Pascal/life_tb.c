#define _POSIX_C_SOURCE 199309L

#include "life.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>

#define TB_WIDTH 320u
#define TB_HEIGHT 240u
#define TB_GENERATIONS 1000u

// Computes elapsed time in milliseconds between two struct timespec samples.
static double elapsed_ms(const struct timespec *start, const struct timespec *end) {
    double sec_diff = (double)(end->tv_sec - start->tv_sec);
    double nsec_diff = (double)(end->tv_nsec - start->tv_nsec) / 1e6;
    return sec_diff * 1000.0 + nsec_diff;
}

// Seeds a repeatable pattern so every boundary starts from an identical grid.
static void seed_pattern(LifeWorld *w) {
    for (uint32_t y = 0u; y < w->height; ++y) {
        for (uint32_t x = 0u; x < w->width; ++x) {
            uint8_t alive = (((x * 37u + y * 17u) % 7u) == 0u || ((x + y * 3u) % 11u) == 0u) ? 1u : 0u;
            set_cell_state(w, x, y, alive);
        }
    }
}

static const char *boundary_name(int boundary) {
    switch (boundary) {
        case BOUNDARY_TOROIDAL:  return "BOUNDARY_TOROIDAL";
        case BOUNDARY_ALIVE_RIM: return "BOUNDARY_ALIVE_RIM";
        case BOUNDARY_EDGE:      return "BOUNDARY_EDGE";
        case BOUNDARY_MIRROR:    return "BOUNDARY_MIRROR";
        default:                 return "UNKNOWN";
    }
}

static int run_boundary_benchmark(int boundary, double target_ms) {
    LifeWorld world;
    if (world_init(&world, TB_WIDTH, TB_HEIGHT) != 0) {
        fprintf(stderr, "Error: failed to initialize %u x %u world for %s.\n",
                TB_WIDTH, TB_HEIGHT, boundary_name(boundary));
        return -1;
    }

    seed_pattern(&world);

    double total_ms = 0.0;
    double worst_ms = 0.0;
    double best_ms = 1e30;

    for (uint32_t gen = 0u; gen < TB_GENERATIONS; ++gen) {
        struct timespec t0, t1;

        if (clock_gettime(CLOCK_MONOTONIC, &t0) != 0) {
            perror("clock_gettime start");
            return -1;
        }

        next_generation(&world, boundary);

        if (clock_gettime(CLOCK_MONOTONIC, &t1) != 0) {
            perror("clock_gettime end");
            return -1;
        }

        double dt_ms = elapsed_ms(&t0, &t1);
        total_ms += dt_ms;
        if (dt_ms > worst_ms) {
            worst_ms = dt_ms;
        }
        if (dt_ms < best_ms) {
            best_ms = dt_ms;
        }
    }

    double avg_ms = total_ms / (double)TB_GENERATIONS;
    double jitter_ms = worst_ms - avg_ms;

    // Require both average and worst-case times to stay within the 60 Hz frame budget.
    int avg_ok = (avg_ms <= target_ms);
    int worst_ok = (worst_ms <= target_ms);
    int passed = (avg_ok && worst_ok);

    printf("Boundary   : %s\n", boundary_name(boundary));
    printf("Target     : %.3f ms/gen (60 Hz)\n", target_ms);
    printf("Average    : %.4f ms [%s]\n", avg_ms, avg_ok ? "OK" : "OVER BUDGET");
    printf("Worst-case : %.4f ms [%s]\n", worst_ms, worst_ok ? "OK" : "OVER BUDGET");
    printf("Best-case  : %.4f ms\n", best_ms);
    printf("Jitter     : %.4f ms (worst - avg)\n", jitter_ms);

    if (passed) {
        printf("Result     : PASS - %s met the %.3f ms target (avg and worst-case).\n\n",
               boundary_name(boundary), target_ms);
    } else {
        printf("Result     : FAIL - %s exceeded the %.3f ms target",
               boundary_name(boundary), target_ms);
        if (!avg_ok && !worst_ok) {
            printf(" on both average and worst-case time.\n\n");
        } else if (!avg_ok) {
            printf(" on average time.\n\n");
        } else {
            printf(" on worst-case time.\n\n");
        }
    }

    return 0;
}

int main(void) {
    const int boundaries[] = {
        BOUNDARY_TOROIDAL,
        BOUNDARY_ALIVE_RIM,
        BOUNDARY_EDGE,
        BOUNDARY_MIRROR
    };
    const size_t num_boundaries = sizeof(boundaries) / sizeof(boundaries[0]);
    const double target_ms = 1000.0 / 60.0; // ~16.67 ms for 60 Hz

    printf("Benchmark: %u x %u grid, %u generations per boundary\n\n",
           TB_WIDTH, TB_HEIGHT, TB_GENERATIONS);

    for (size_t i = 0; i < num_boundaries; ++i) {
        if (run_boundary_benchmark(boundaries[i], target_ms) != 0) {
            return 1;
        }
    }

    return 0;
}