#!/bin/sh
# Test chuong trinh chinh: ma thoat + noi dung in ra.
# Cach chay: sh tests/test_cli.sh build/ranc_sim
SIM="$1"
OUT="${TMPDIR:-/tmp}/ranc_cli_$$.txt"
OUTDIR="build/test_cli_out"
fail=0

# run <ten> <ma thoat mong doi> <chuoi phai co trong output> -- <tham so...>
run() {
    name="$1"; want_rc="$2"; want_txt="$3"; shift 4
    "$SIM" "$@" >"$OUT" 2>&1
    rc=$?
    if [ "$rc" -ne "$want_rc" ]; then
        printf '  %-40s LOI (ma thoat %s, can %s)\n' "$name" "$rc" "$want_rc"
        sed 's/^/    | /' "$OUT"
        fail=1
    elif ! grep -qF -- "$want_txt" "$OUT"; then
        printf '  %-40s LOI (thieu "%s")\n' "$name" "$want_txt"
        sed 's/^/    | /' "$OUT"
        fail=1
    else
        printf '  %-40s ok\n' "$name"
    fi
}

echo "test_cli"
run cli_set_khoa_sai        1 "khong_co=1"                 -- --set khong_co=1
run cli_set_gia_tri_sai     1 "row_scan=xx"                -- --set row_scan=xx
run cli_config_khong_co     1 "khong_co.json"              -- --config khong_co.json
run cli_tham_so_la          2 "tuy chon khong ro"          -- --bogus
run cli_mac_dinh_256_dong   0 "so dong SRAM = 256"         -- --ticks 2 --no-events --out "$OUTDIR"
run cli_mac_dinh_sim_ok     0 "sim_run: ok"                -- --ticks 2 --no-events --out "$OUTDIR"
run cli_sram_4kb_canh_bao   0 "canh bao: SRAM 4096 byte chi chua 89 dong" \
                            -- --set sram_capacity_bytes=4096 --ticks 1 --no-events --out "$OUTDIR"
run cli_model_ok            0 "model_json_load: ok (2 core, 4 packet" \
                            -- --model fixtures/two_core.json --ticks 16 --out "$OUTDIR"
# output.txt phai giong het simulator RANC goc
if cmp -s "$OUTDIR/output.txt" fixtures/golden/two_core.out.txt; then
    printf '  %-40s ok\n' cli_output_giong_ban_goc
else
    printf '  %-40s LOI\n' cli_output_giong_ban_goc
    fail=1
fi
for f in output.txt summary.csv events.csv calls.csv; do
    if [ -s "$OUTDIR/$f" ]; then
        printf '  %-40s ok\n' "cli_co_file_$f"
    else
        printf '  %-40s LOI (thieu %s)\n' "cli_co_file_$f" "$f"
        fail=1
    fi
done
run cli_model_toa_do_sai    1 "ngoai luoi"                 -- --model fixtures/bad_coords.json
run cli_model_sram_thieu    1 "chi chua 1 dong" \
                            -- --set sram_capacity_bytes=46 --model fixtures/two_core.json

rm -f "$OUT"
rm -rf "$OUTDIR"
exit $fail
