#ifndef LIFE_H
#define LIFE_H

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#define WORLD_BUDGET_BYTES (64u * 1024u)
#define MAX_GRID_BYTES     (WORLD_BUDGET_BYTES / 2u)
#define MAX_WORDS_PER_GRID (MAX_GRID_BYTES / sizeof(uint64_t))

#define BOUNDARY_EDGE      0
#define BOUNDARY_TOROIDAL  1
#define BOUNDARY_MIRROR    2
#define BOUNDARY_ALIVE_RIM 3

#define MAX_CELLS (512ULL * 512ULL)

//structure used for parsing the command inputs
typedef struct {
    uint32_t generations;
    int boundary;
    const char *input_path;
    const char *output_path;
    uint32_t delay;
    uint32_t width;
    uint32_t height;
} CliArgs;

//structure with the world parametters 
typedef struct {
    uint32_t width;
    uint32_t height;
    size_t word_count;
    uint64_t buffer_a[MAX_WORDS_PER_GRID];
    uint64_t buffer_b[MAX_WORDS_PER_GRID];
    uint64_t *current;
    uint64_t *next;
} LifeWorld;

static_assert(sizeof(((LifeWorld *)0)->buffer_a) + sizeof(((LifeWorld *)0)->buffer_b) <= WORLD_BUDGET_BYTES, //ensures not to exceed memory
              "World buffers exceed 64 KiB budget");

int world_init(LifeWorld *w, uint32_t width, uint32_t height); //initializes the world
void set_cell_state(LifeWorld *w, uint32_t x, uint32_t y, uint8_t alive); //set of a cell is dead or alive 
uint8_t get_cell_state(const LifeWorld *w, int32_t x, int32_t y, int boundary); //chechs the status of a cell 
uint8_t num_neighbors(const LifeWorld *w, uint32_t x, uint32_t y, int boundary); //checks the cell arround one cell
uint8_t get_next_state(const LifeWorld *w, uint32_t x, uint32_t y, int boundary); //updates a cell state
void next_generation(LifeWorld *w, int boundary); //produces the next generation 
void print_world(const LifeWorld *w, int boundary); //prints the current generations .dead *alive
void print_memory_usage(const LifeWorld *w); //auxiliary function to check memory usage mainly for debug purpose
int load_world_from_file(LifeWorld *w, const char *path); //takes in charge input file
int save_world_to_file(const LifeWorld *w, const char *path, int boundary); //saves last generation in output file 
void print_world_in_place(const LifeWorld *w, int boundary, uint32_t generation); //used to generate the ilusion of the prints being animated
int parse_args(int argc, char *argv[], CliArgs *out); //parse all the input commands and generate error messages when needed


#ifdef __cplusplus
}
#endif

#endif /* LIFE_H */