#ifndef RANC_INPUT_MAP_H
#define RANC_INPUT_MAP_H

#include <stdint.h>

#include "model_json.h"
#include "ranc_config.h"

/* Anh xa anh dau vao (MNIST 28x28 = 784 pixel) thanh packet, giong
 * rancutils.teaconversion.create_packets cua RANC goc:
 *   - lat cat j = [start_j, end_j) cua meta -> core (j, 0);
 *   - pixel start_j + i -> axon i;
 *   - pixel >= 128 (tuc round(pixel/255) == 1) -> 1 packet, destination_tick = 0;
 *   - anh k bom o tick k; thu tu: het core 0 (axon tang dan) roi core 1, ... */

#define MNIST_PIXELS          784u
#define INPUT_SPIKE_THRESHOLD 128u

/* Meta cua MNIST config 1: 4 lat cat [176j, 176j+256), 10 lop, buoc pooling 10. */
void model_meta_config1(ranc_model_meta *meta);

/* Them packet cua 1 anh (num_px pixel) vao tick 'tick' cua m.
 * Kiem tra: moi lat cat nam trong [0, num_px], dai <= A, core (j,0) trong luoi.
 * Loi -> ma am, m giu nguyen. */
int input_map_image(ranc_model *m, const ranc_model_meta *meta,
                    const ranc_config *cfg, const uint8_t *px, uint32_t num_px,
                    uint32_t tick);

/* n anh lien tiep (moi anh num_px pixel): anh k -> tick first_tick + k.
 * Loi o anh nao thi dung lai va bo het cac anh cua lan goi nay. */
int input_map_images(ranc_model *m, const ranc_model_meta *meta,
                     const ranc_config *cfg, const uint8_t *images,
                     uint32_t num_px, uint32_t n, uint32_t first_tick);

/* Doc n anh (tu anh 'first') trong file IDX anh cua MNIST
 * (vd data/mnist/t10k-images-idx3-ubyte) thanh mang pixel uint8 lien tiep.
 * *px do ham cap phat (goi free), *num_px = so pixel moi anh (784).
 * Loi: RANC_ERR_IO (khong mo/doc duoc), RANC_ERR_RANGE (header sai,
 * anh vuot qua so anh trong file), RANC_ERR_CAPACITY (het bo nho). */
int input_map_load_idx(const char *path, uint32_t first, uint32_t n,
                       uint8_t **px, uint32_t *num_px);

/* Doc n nhan (0..9) tu file IDX nhan (vd t10k-labels-idx1-ubyte). */
int input_map_load_idx_labels(const char *path, uint32_t first, uint32_t n,
                              uint8_t *labels);

#endif
