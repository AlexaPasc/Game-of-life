#define _POSIX_C_SOURCE 199309L

#include "life.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>

#define SLEEP_TIME 125

//used to set the frequency of the simulation
static void sleep_ms(long ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000L;
    ts.tv_nsec = (ms % 1000L) * 1000000L;
    nanosleep(&ts, NULL);
}



int main(int argc, char *argv[]) {
    CliArgs args;
    if (parse_args(argc, argv, &args) != 0) { //parsing the commands to check if valid --width --height --generation --delay --boundary
        return 1;
    }
    //declaration of the lifeworld object based on the input file checking again if it does not exceed memory capacity
    LifeWorld world;
    if (load_world_from_file(&world, args.input_path) != 0) {
        fprintf(stderr, "Failed to load grid from %s\n", args.input_path);
        return 1;
    }
    // prints the actual generation and then evolves to the next one with the correct boundary mode
    for (uint32_t gen = 0u; gen <= args.generations; ++gen) {
        print_world_in_place(&world, args.boundary, gen);
        if (gen < args.generations) {
            sleep_ms(args.delay);
            next_generation(&world, args.boundary);
        }
    }
    //saves last printed generation to an output file if able
    if (save_world_to_file(&world, args.output_path, args.boundary) != 0) {
        fprintf(stderr, "Failed to save final grid to %s\n", args.output_path);
        return 1;
    }

    printf("\nSaved final grid to %s\n", args.output_path);
    return 0;
}