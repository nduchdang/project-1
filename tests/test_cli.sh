#!/bin/sh
# Test chuong trinh chinh: ma thoat + noi dung in ra.
# Cach chay: sh tests/test_cli.sh build/ranc_sim
SIM="$1"
OUT="${TMPDIR:-/tmp}/ranc_cli_$$.txt"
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
run cli_mac_dinh_256_dong   3 "so dong SRAM = 256"         --
run cli_mac_dinh_not_impl   3 "sim_run: not implemented"   --
run cli_sram_4kb_canh_bao   3 "canh bao: SRAM 4096 byte chi chua 89 dong" \
                            -- --set sram_capacity_bytes=4096
run cli_model_ok             3 "model_json_load: ok (2 core, 4 packet" \
                            -- --model fixtures/two_core.json
run cli_model_toa_do_sai    1 "ngoai luoi"                 -- --model fixtures/bad_coords.json
run cli_model_sram_thieu    1 "chi chua 1 dong" \
                            -- --set sram_capacity_bytes=46 --model fixtures/two_core.json

rm -f "$OUT"
exit $fail
