#ifndef RANC_CORE_SRAM_H
#define RANC_CORE_SRAM_H

#include <stdint.h>

#include "profiler.h"
#include "ranc_config.h"

/* CSRAM cua mot core: mang cac dong, moi dong row_bits bit (mac dinh 368).
 * So dong toi da = floor(sram_capacity_bytes * 8 / row_bits). */
typedef struct {
    uint32_t row_bits;
    uint32_t row_words;  /* so uint64_t moi dong */
    uint32_t num_rows;
    uint64_t *data;      /* [num_rows * row_words] */
    profiler_t *prof;      /* co the NULL */
    uint32_t core_id;
} core_sram;

uint32_t core_sram_max_rows(const ranc_config *cfg);

int  core_sram_init(core_sram *s, const ranc_config *cfg, profiler_t *prof,
                    uint32_t core_id);
void core_sram_free(core_sram *s);

/* Doc/ghi ca dong (row_words word), co dem SRAM_READ / SRAM_WRITE. */
int core_sram_read(core_sram *s, uint32_t row, uint64_t *out);
int core_sram_write(core_sram *s, uint32_t row, const uint64_t *in);

/* Doc / ghi cac bit co mask = 1 cua mot dong (row_words word), 1 lan truy cap.
 * Dem SRAM_READ / SRAM_WRITE voi dung so bit cua mask. Bit ngoai mask cua
 * 'out' (khi doc) hoac cua SRAM (khi ghi) giu nguyen. mask phai nam trong
 * row_bits bit va khac 0. Loi -> khong doi gi, khong dem. */
int core_sram_read_masked(core_sram *s, uint32_t row, const uint64_t *mask,
                          uint64_t *out);
int core_sram_write_masked(core_sram *s, uint32_t row, const uint64_t *mask,
                           const uint64_t *in);

/* Ghi mot phan dong: 'width' bit thap (1..32) cua 'value' vao dong 'row',
 * bat dau tu bit 'off'. Dem SRAM_WRITE voi dung 'width' bit (dung cho
 * writeback = potential: chi ghi truong v). Loi -> khong ghi, khong dem. */
int core_sram_write_bits(core_sram *s, uint32_t row, uint32_t off,
                         uint32_t width, uint32_t value);

/* Truy cap truc tiep de nap du lieu ban dau: KHONG dem su kien.
 * Tra NULL neu row ngoai mien. */
uint64_t *core_sram_row_mut(core_sram *s, uint32_t row);

#endif
