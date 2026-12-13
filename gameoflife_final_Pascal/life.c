#include "life.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// Converts 2D cell coordinates (x, y) into a 64-bit word index and bit offset.
static inline void cell_bit_location(uint32_t width, uint32_t x, uint32_t y,
                                     size_t *word_idx, uint32_t *bit_idx) {
    size_t cell_index = (size_t)y * (size_t)width + (size_t)x;
    *word_idx = cell_index / 64u;
    *bit_idx = (uint32_t)(cell_index % 64u);
}

// Sets or clears a single cell bit inside a raw 64-bit grid buffer.
static inline void set_cell_in_buffer(uint64_t *buf, uint32_t width, uint32_t height,
                                      uint32_t x, uint32_t y, uint8_t alive) {
    if (x >= width || y >= height) {
        return;
    }
    size_t word_idx;
    uint32_t bit_idx;
    cell_bit_location(width, x, y, &word_idx, &bit_idx);
    uint64_t mask = UINT64_C(1) << bit_idx;
    if (alive) {
        buf[word_idx] |= mask;
    } else {
        buf[word_idx] &= ~mask;
    }
}

// Folds out-of-range coordinates back into [0, len - 1] like a mirror.
static int32_t reflect_coord(int32_t v, int32_t len) {
    if (len <= 1) {
        return 0;
    }
    while (v < 0 || v >= len) {
        if (v < 0) {
            v = -v - 1;
        }
        if (v >= len) {
            v = 2 * len - 1 - v;
        }
    }
    return v;
}

// Reads a cell bit from w->current assuming (ux, uy) is already in bounds.
static uint8_t read_bit_unchecked(const LifeWorld *w, uint32_t ux, uint32_t uy) {
    size_t word_idx;
    uint32_t bit_idx;
    cell_bit_location(w->width, ux, uy, &word_idx, &bit_idx);
    return (uint8_t)((w->current[word_idx] >> bit_idx) & UINT64_C(1));
}

// Validates dimensions/limits and initializes double-buffered bit arrays.
int world_init(LifeWorld *w, uint32_t width, uint32_t height) {
    if (w == NULL || width == 0u || height == 0u) {
        return -1;
    }
    // Guard against size_t overflow before multiplying width * height.
    if ((size_t)width > SIZE_MAX / (size_t)height) {
        return -1;
    }

    size_t total_bits = (size_t)width * (size_t)height;
    size_t required_bytes = (total_bits + 7u) / 8u;
    if (required_bytes > MAX_GRID_BYTES) {
        return -1;
    }

    size_t words = (total_bits + 63u) / 64u;
    if (words > MAX_WORDS_PER_GRID) {
        return -1;
    }

    memset(w->buffer_a, 0, sizeof(w->buffer_a));
    memset(w->buffer_b, 0, sizeof(w->buffer_b));
    w->width = width;
    w->height = height;
    w->word_count = words;
    w->current = w->buffer_a;
    w->next = w->buffer_b;
    return 0;
}

// Updates a cell in the active (current) generation buffer.
void set_cell_state(LifeWorld *w, uint32_t x, uint32_t y, uint8_t alive) {
    if (w == NULL) {
        return;
    }
    set_cell_in_buffer(w->current, w->width, w->height, x, y, alive);
}

// Returns cell state (0 or 1), applying the chosen boundary mode outside the grid.
uint8_t get_cell_state(const LifeWorld *w, int32_t x, int32_t y, int boundary) {
    if (w == NULL || w->width == 0u || w->height == 0u) {
        return 0u;
    }

    int32_t width = (int32_t)w->width;
    int32_t height = (int32_t)w->height;

    // Fast path for coordinates inside the grid.
    if (x >= 0 && x < width && y >= 0 && y < height) {
        return read_bit_unchecked(w, (uint32_t)x, (uint32_t)y);
    }

    // Out-of-bounds handling per boundary rule.
    switch (boundary) {
        case BOUNDARY_EDGE:
            return 0u;

        case BOUNDARY_ALIVE_RIM:
            return 1u;

        case BOUNDARY_TOROIDAL: {
            // Double modulo handles negative indices cleanly.
            int32_t wx = ((x % width) + width) % width;
            int32_t wy = ((y % height) + height) % height;
            return read_bit_unchecked(w, (uint32_t)wx, (uint32_t)wy);
        }

        case BOUNDARY_MIRROR: {
            int32_t mx = reflect_coord(x, width);
            int32_t my = reflect_coord(y, height);
            return read_bit_unchecked(w, (uint32_t)mx, (uint32_t)my);
        }

        default:
            return 0u;
    }
}

// Counts live cells among the 8 surrounding Moore neighbors of (x, y).
uint8_t num_neighbors(const LifeWorld *w, uint32_t x, uint32_t y, int boundary) {
    uint8_t count = 0u;
    int32_t cx = (int32_t)x;
    int32_t cy = (int32_t)y;

    for (int32_t dy = -1; dy <= 1; ++dy) {
        for (int32_t dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            count += get_cell_state(w, cx + dx, cy + dy, boundary);
        }
    }
    return count;
}

// Applies Conway's Game of Life rules to compute state for the next generation.
uint8_t get_next_state(const LifeWorld *w, uint32_t x, uint32_t y, int boundary) {
    uint8_t alive = get_cell_state(w, (int32_t)x, (int32_t)y, boundary);
    uint8_t neighbors = num_neighbors(w, x, y, boundary);

    if (alive) {
        // Live cell survives only with 2 or 3 live neighbors.
        return (neighbors == 2u || neighbors == 3u) ? 1u : 0u;
    }
    // Dead cell becomes alive only with exactly 3 live neighbors.
    return (neighbors == 3u) ? 1u : 0u;
}

// Advances the world by one generation and swaps current/next buffers.
void next_generation(LifeWorld *w, int boundary) {
    if (w == NULL) {
        return;
    }

    memset(w->next, 0, w->word_count * sizeof(uint64_t));

    for (uint32_t y = 0u; y < w->height; ++y) {
        for (uint32_t x = 0u; x < w->width; ++x) {
            uint8_t next_alive = get_next_state(w, x, y, boundary);
            set_cell_in_buffer(w->next, w->width, w->height, x, y, next_alive);
        }
    }

    // Swap pointers so w->current points to the newly computed generation.
    uint64_t *tmp = w->current;
    w->current = w->next;
    w->next = tmp;
}

// Prints the grid to stdout using '*' for alive and '.' for dead cells.
void print_world(const LifeWorld *w, int boundary) {
    if (w == NULL) {
        return;
    }

    for (uint32_t y = 0u; y < w->height; ++y) {
        for (uint32_t x = 0u; x < w->width; ++x) {
            putchar(get_cell_state(w, (int32_t)x, (int32_t)y, boundary) ? '*' : '.');
            if (x + 1u < w->width) {
                putchar(' ');
            }
        }
        putchar('\n');
    }
    putchar('\n');
}

// Logs grid dimensions, bit/word counts, and double-buffer memory usage.
void print_memory_usage(const LifeWorld *w) {
    if (w == NULL) {
        printf("Memory usage: world is NULL\n");
        return;
    }

    size_t bits_used = (size_t)w->width * (size_t)w->height;
    size_t bytes_used = w->word_count * sizeof(uint64_t) * 2u;
    size_t budget_bytes = (size_t)WORLD_BUDGET_BYTES;
    size_t remaining_bytes = (bytes_used <= budget_bytes) ? (budget_bytes - bytes_used) : 0u;

    printf("Grid: %u x %u | Bits: %zu | Words/grid: %zu | Bytes used (double-buffered): %zu / %zu | Remaining: %zu bytes\n",
           w->width,
           w->height,
           bits_used,
           w->word_count,
           bytes_used,
           budget_bytes,
           remaining_bytes);
}

// Clears the terminal once on first call, then moves cursor home on later calls.
static void clear_screen_once(int *cleared) {
    if (!(*cleared)) {
        printf("\x1b[2J");
        *cleared = 1;
    }
    printf("\x1b[H");
}

// Redraws the current generation in place in the terminal using ANSI escapes.
void print_world_in_place(const LifeWorld *w, int boundary, uint32_t generation) {
    static int cleared = 0;

    if (w == NULL) {
        return;
    }

    clear_screen_once(&cleared);
    printf("Generation %u (%u x %u, boundary=%d)\n",
           generation, w->width, w->height, boundary);

    for (uint32_t y = 0u; y < w->height; ++y) {
        for (uint32_t x = 0u; x < w->width; ++x) {
            putchar(get_cell_state(w, (int32_t)x, (int32_t)y, boundary) ? '*' : '.');
            if (x + 1u < w->width) {
                putchar(' ');
            }
        }
        putchar('\n');
    }
    fflush(stdout);
}

// Loads an ASCII grid from a file ('*' = alive, anything else = dead).
int load_world_from_file(LifeWorld *w, const char *path) {
    if (w == NULL || path == NULL) {
        return -1;
    }

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        return -1;
    }

    // First pass: measure non-empty line count (height) and max line length (width).
    uint32_t height = 0u;
    uint32_t width = 0u;
    char line[4096];

    while (fgets(line, sizeof(line), fp) != NULL) {
        size_t len = strlen(line);
        while (len > 0u && (line[len - 1u] == '\n' || line[len - 1u] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0u) {
            continue;
        }
        height++;
        if ((uint32_t)len > width) {
            width = (uint32_t)len;
        }
    }

    if (height == 0u || width == 0u) {
        fclose(fp);
        return -1;
    }

    if (world_init(w, width, height) != 0) {
        fclose(fp);
        return -1;
    }

    // Second pass: rewind and populate live cells into the world grid.
    rewind(fp);
    uint32_t y = 0u;
    while (fgets(line, sizeof(line), fp) != NULL && y < height) {
        size_t len = strlen(line);
        while (len > 0u && (line[len - 1u] == '\n' || line[len - 1u] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0u) {
            continue;
        }
        for (uint32_t x = 0u; x < (uint32_t)len; ++x) {
            if (line[x] == '*') {
                set_cell_state(w, x, y, 1u);
            } else {
                set_cell_state(w, x, y, 0u);
            }
        }
        y++;
    }

    fclose(fp);
    return 0;
}

// Writes the grid to a compact text file (no spaces between cells per row).
int save_world_to_file(const LifeWorld *w, const char *path, int boundary) {
    if (w == NULL || path == NULL) {
        return -1;
    }

    FILE *fp = fopen(path, "w");
    if (fp == NULL) {
        return -1;
    }

    for (uint32_t y = 0u; y < w->height; ++y) {
        for (uint32_t x = 0u; x < w->width; ++x) {
            fputc(get_cell_state(w, (int32_t)x, (int32_t)y, boundary) ? '*' : '.', fp);
        }
        fputc('\n', fp);
    }

    fclose(fp);
    return 0;
}

// Parses and validates command-line flags into CliArgs; returns 0 on success, -1 on error.
int parse_args(int argc, char *argv[], CliArgs *out) {
    // Set default values before scanning arguments.
    out->generations = 100;
    out->boundary = BOUNDARY_TOROIDAL;
    out->input_path = NULL;
    out->output_path = "output.txt";
    out->delay = 125;
    out->width = 0;
    out->height = 0;

    int has_width = 0;
    int has_height = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--generation") == 0) {
            if (i + 1 < argc) {
                char *endptr;
                long val = strtol(argv[i + 1], &endptr, 10);

                if (*endptr != '\0' || endptr == argv[i + 1] || val < 0) {
                    fprintf(stderr, "Error: '%s' is not a valid positive integer.\n", argv[i + 1]);
                    return -1;
                }

                out->generations = (uint32_t)val;
                i++;
            } else {
                fprintf(stderr, "Error: --generation requires a number.\n");
                return -1;
            }
        } else if (strcmp(argv[i], "--boundary") == 0) {
            if (i + 1 < argc) {
                if (strcmp(argv[i + 1], "BOUNDARY_TOROIDAL") == 0) {
                    out->boundary = BOUNDARY_TOROIDAL;
                } else if (strcmp(argv[i + 1], "BOUNDARY_ALIVE_RIM") == 0) {
                    out->boundary = BOUNDARY_ALIVE_RIM;
                } else if (strcmp(argv[i + 1], "BOUNDARY_EDGE") == 0) {
                    out->boundary = BOUNDARY_EDGE;
                } else if (strcmp(argv[i + 1], "BOUNDARY_MIRROR") == 0) {
                    out->boundary = BOUNDARY_MIRROR;
                } else {
                    fprintf(stderr, "Error: Invalid boundary '%s'.\n", argv[i + 1]);
                    return -1;
                }
                i++;
            } else {
                fprintf(stderr, "Error: --boundary requires a value.\n");
                return -1;
            }
        } else if (strcmp(argv[i], "--in") == 0) {
            if (i + 1 < argc) {
                out->input_path = argv[i + 1];
                i++;
            } else {
                fprintf(stderr, "Error: --in requires a filename.\n");
                return -1;
            }
        } else if (strcmp(argv[i], "--out") == 0) {
            if (i + 1 < argc) {
                out->output_path = argv[i + 1];
                i++;
            } else {
                fprintf(stderr, "Error: --out requires a filename.\n");
                return -1;
            }
        } else if (strcmp(argv[i], "--delay") == 0) {
            if (i + 1 < argc) {
                char *endptr;
                long val = strtol(argv[i + 1], &endptr, 10);

                if (*endptr != '\0' || endptr == argv[i + 1] || val < 0) {
                    fprintf(stderr, "Error: '%s' is not a valid positive integer.\n", argv[i + 1]);
                    return -1;
                }

                out->delay = (uint32_t)val;
                i++;
            } else {
                fprintf(stderr, "Error: --delay requires a number.\n");
                return -1;
            }
        } else if (strcmp(argv[i], "--width") == 0) {
            if (i + 1 < argc) {
                char *endptr;
                long val = strtol(argv[i + 1], &endptr, 10);

                // Require a strictly positive integer fitting in uint32_t.
                if (*endptr != '\0' || endptr == argv[i + 1] || val <= 0 || val > UINT32_MAX) {
                    fprintf(stderr, "Error: '%s' is not a valid positive integer.\n", argv[i + 1]);
                    return -1;
                }

                out->width = (uint32_t)val;
                has_width = 1;
                i++;
            } else {
                fprintf(stderr, "Error: --width requires a number.\n");
                return -1;
            }
        } else if (strcmp(argv[i], "--height") == 0) {
            if (i + 1 < argc) {
                char *endptr;
                long val = strtol(argv[i + 1], &endptr, 10);

                // Require a strictly positive integer fitting in uint32_t.
                if (*endptr != '\0' || endptr == argv[i + 1] || val <= 0 || val > UINT32_MAX) {
                    fprintf(stderr, "Error: '%s' is not a valid positive integer.\n", argv[i + 1]);
                    return -1;
                }

                out->height = (uint32_t)val;
                has_height = 1;
                i++;
            } else {
                fprintf(stderr, "Error: --height requires a number.\n");
                return -1;
            }
        } else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            return -1;
        }
    }

    // Enforce required arguments.
    if (out->input_path == NULL) {
        fprintf(stderr, "Error: --in <file> is required.\n");
        return -1;
    }

    if (!has_width || !has_height) {
        fprintf(stderr, "Error: both --width and --height are required.\n");
        return -1;
    }

    // Check total area against MAX_CELLS using 64-bit arithmetic to avoid overflow.
    uint64_t total_cells = (uint64_t)out->width * (uint64_t)out->height;
    if (total_cells > MAX_CELLS) {
        fprintf(stderr,
                "Error: %u x %u (%llu cells) exceeds maximum allowed size of 512 x 512 (%llu cells).\n",
                out->width,
                out->height,
                (unsigned long long)total_cells,
                (unsigned long long)MAX_CELLS);
        return -1;
    }

    return 0;
}