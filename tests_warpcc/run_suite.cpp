// MIT License, see LICENSE
// Copyright (c) 2026 Charles Scott Bradley
// Self-contained C++23 perfection verification suite for warpcc across macOS & Linux.

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

int run_cmd(const std::string& cmd) {
    std::printf("[RUN] %s\n", cmd.c_str());
    std::fflush(stdout);
    int rc = std::system(cmd.c_str());
    if (rc != 0) std::printf("[FAIL] exit=%d cmd=%s\n", rc, cmd.c_str());
    return rc;
}

} // namespace

int main(int argc, char** argv) {
    std::string cc = argc > 1 ? argv[1] : "./build/warpcc";
    std::string os = argc > 2 ? argv[2] : "macos";
    bool macos = (os == "macos");
    std::string ext = macos ? ".dylib" : ".so";
    std::string rpath = macos ? "-Wl,-rpath,@executable_path" : "'-Wl,-rpath,$ORIGIN'";
    std::string id_math = macos ? "-install_name @rpath/libmath_cpp.dylib" : "-Wl,-soname,libmath_cpp.so";
    std::string id_hard = macos ? "-install_name @rpath/libhardened.dylib" : "-Wl,-soname,libhardened.so";
    std::string id_omp = macos ? "-install_name @rpath/libomp_dot.dylib" : "-Wl,-soname,libomp_dot.so";
    std::string host_cc = macos ? "clang++" : "g++";
    std::string dl_flag = macos ? "" : "-ldl ";

    struct Step {
        const char* name;
        std::string cmd;
    };
    std::vector<Step> steps;

    // --- Piece 1: Shared Libraries & dlopen ---
    steps.push_back({"build_shared_lib",
                     cc + " -std=c++23 -O3 -shared -fPIC " + id_math + " tests_warpcc/libmath_cpp.cpp -o tests_warpcc/libmath_cpp" + ext});
    steps.push_back({"build_dlopen_host",
                     cc + " -std=c++23 -O3 tests_warpcc/test_dlopen.cpp -o tests_warpcc/test_dlopen"});
    steps.push_back({"run_dlopen_host",
                     "./tests_warpcc/test_dlopen ./tests_warpcc/libmath_cpp" + ext});
    steps.push_back({"build_sys_dlopen_host",
                     host_cc + " -std=c++20 tests_warpcc/test_dlopen.cpp " + dl_flag + "-o tests_warpcc/test_dlopen_sys"});
    steps.push_back({"run_sys_dlopen_host",
                     "./tests_warpcc/test_dlopen_sys ./tests_warpcc/libmath_cpp" + ext});

    // Hardened shared lib (data exports, C++ exceptions, TLS/std::thread, OpenMP, 7-int ABI, switch)
    steps.push_back({"build_hardened_so",
                     cc + " -std=c++23 -O3 -shared -fPIC -fopenmp " + id_hard + " tests_warpcc/libhardened.cpp -o tests_warpcc/libhardened" + ext});
    steps.push_back({"build_hardened_dlopen_warpcc",
                     cc + " -std=c++23 -O3 tests_warpcc/test_hardened_dlopen.cpp -o tests_warpcc/test_hardened_dlopen"});
    steps.push_back({"run_hardened_dlopen_warpcc",
                     "./tests_warpcc/test_hardened_dlopen ./tests_warpcc/libhardened" + ext});
    steps.push_back({"build_hardened_dlopen_sys",
                     host_cc + " -std=c++20 tests_warpcc/test_hardened_dlopen.cpp " + dl_flag + "-o tests_warpcc/test_hardened_dlopen_sys"});
    steps.push_back({"run_hardened_dlopen_sys",
                     "./tests_warpcc/test_hardened_dlopen_sys ./tests_warpcc/libhardened" + ext});
    steps.push_back({"run_hardened_python_ctypes",
                     "python3 -c \"import ctypes; l=ctypes.CDLL('./tests_warpcc/libhardened" + ext
                     + "'); assert l.ctor_vec_sum()==204; g=ctypes.c_int.in_dll(l,'g_scale'); assert g.value==10; g.value=19; "
                     + "assert l.scale_val(3)==57; assert l.sum7(1,2,3,4,5,6,7)==140; assert l.throw_and_catch(-5)==1005; "
                     + "assert l.tls_and_threads_test(11)==1; l.omp_sum_in_so.restype=ctypes.c_int64; "
                     + "assert l.omp_sum_in_so(1000)==500500; print('PYTHON_CTYPES PASS')\""});

    // Tail calls, calls to code addresses, and asm barriers in a shared library
    steps.push_back({"build_tailcalls_so",
                     cc + " -std=c++23 -O2 -shared -fPIC tests_warpcc/libtailcalls.cpp -o tests_warpcc/libtailcalls" + ext});
    steps.push_back({"build_tailcalls_host",
                     host_cc + " -std=c++20 tests_warpcc/test_tailcalls.cpp " + dl_flag + "-o tests_warpcc/test_tailcalls"});
    steps.push_back({"run_tailcalls", "./tests_warpcc/test_tailcalls ./tests_warpcc/libtailcalls" + ext});

    // --- Piece 2: External Shared-Library Linking ---
    steps.push_back({"build_zlib_link",
                     cc + " -std=c++23 -O3 tests_warpcc/test_zlib.cpp -lz -o tests_warpcc/test_zlib"});
    steps.push_back({"run_zlib_link", "./tests_warpcc/test_zlib"});
    steps.push_back({"build_sys_ext_lib",
                     host_cc + " -std=c++20 -O3 -shared -fPIC "
                     + (macos ? "-install_name @rpath/libclang_ext.dylib" : "-Wl,-soname,libclang_ext.so")
                     + " tests_warpcc/clang_ext.cpp -o tests_warpcc/libclang_ext" + ext});
    steps.push_back({"build_ext_multi_link",
                     cc + " -std=c++23 -O3 tests_warpcc/test_ext_link.cpp -L./tests_warpcc -lclang_ext tests_warpcc/libmath_cpp" + ext
                     + " " + rpath + " -o tests_warpcc/test_ext_link"});
    steps.push_back({"run_ext_multi_link", "./tests_warpcc/test_ext_link"});
    steps.push_back({"build_omp_shared_lib",
                     cc + " -std=c++23 -O3 -shared -fPIC -fopenmp " + id_omp + " tests_warpcc/libomp_dot.cpp -o tests_warpcc/libomp_dot" + ext});
    steps.push_back({"build_all3_combo",
                     cc + " -std=c++23 -O3 tests_warpcc/test_all3.cpp -L./tests_warpcc -lomp_dot -lz " + rpath + " -o tests_warpcc/test_all3"});
    steps.push_back({"run_all3_combo", "./tests_warpcc/test_all3"});
    steps.push_back({"build_dyn_omp_combo",
                     cc + " -std=c++23 -O3 -fopenmp tests_warpcc/test_dyn_omp_combo.cpp -lz -o tests_warpcc/test_dyn_omp_combo"});
    steps.push_back({"run_dyn_omp_combo",
                     "./tests_warpcc/test_dyn_omp_combo ./tests_warpcc/libhardened" + ext});

    if (macos) {
        steps.push_back({"build_sqlite3_link",
                         cc + " -std=c++23 -O3 tests_warpcc/test_sqlite.cpp -lsqlite3 -o tests_warpcc/test_sqlite"});
        steps.push_back({"run_sqlite3_link", "./tests_warpcc/test_sqlite"});
        steps.push_back({"build_macos_frameworks",
                         cc + " -std=c++23 -O3 tests_warpcc/test_macos_frameworks.cpp -liconv -framework CoreFoundation -o tests_warpcc/test_macos_frameworks"});
        steps.push_back({"run_macos_frameworks", "./tests_warpcc/test_macos_frameworks"});
    }

    // --- Piece 3: OpenMP 4.5 ---
    steps.push_back({"build_openmp_perf",
                     cc + " -std=c++23 -O3 -fopenmp tests_warpcc/test_openmp.cpp -o tests_warpcc/test_openmp"});
    steps.push_back({"run_openmp_perf", "./tests_warpcc/test_openmp"});
    steps.push_back({"build_omp_unit_obj",
                     cc + " -std=c++23 -O3 -fopenmp -c tests_warpcc/omp_unit.cpp -o tests_warpcc/omp_unit.o"});
    steps.push_back({"build_omp_stress_O3",
                     cc + " -std=c++23 -O3 -fopenmp tests_warpcc/test_omp_stress.cpp tests_warpcc/omp_unit.o -o tests_warpcc/test_omp_stress"});
    steps.push_back({"run_omp_stress_O3", "./tests_warpcc/test_omp_stress"});
    steps.push_back({"build_omp_stress_O0",
                     cc + " -std=c++23 -O0 -fopenmp tests_warpcc/test_omp_stress.cpp tests_warpcc/omp_unit.cpp -o tests_warpcc/test_omp_stress_O0"});
    steps.push_back({"run_omp_stress_O0", "./tests_warpcc/test_omp_stress_O0"});
    steps.push_back({"diff_opt_zlib",
                     cc + " --diff-opt -std=c++23 -lz tests_warpcc/test_zlib.cpp < /dev/null"});
    steps.push_back({"diff_opt_omp_dyn_combo",
                     cc + " --diff-opt -std=c++23 -fopenmp -lz tests_warpcc/test_dyn_omp_combo.cpp < /dev/null"});

    // --- Piece 4: ARM64 Performance & Correctness Upgrades (Fixes A, B, C) ---
    steps.push_back({"build_a64_perf_O3",
                     cc + " -std=c++23 -O3 tests_warpcc/test_a64_perf.cpp -o tests_warpcc/test_a64_perf"});
    steps.push_back({"run_a64_perf_O3", "./tests_warpcc/test_a64_perf"});
    steps.push_back({"diff_opt_a64_perf",
                     cc + " --diff-opt -std=c++23 tests_warpcc/test_a64_perf.cpp < /dev/null"});

    // --- Piece 5: ARM64 NEON Auto-Vectorization, DotProd/Q1.15/smlal, & ccmp Fusion (Fix D) ---
    std::string os_macro = macos ? "-DFTL_ARCH_A64 -DFTL_OS_MACOS" : "-DFTL_ARCH_A64 -DFTL_OS_LINUX -fsigned-char";
    steps.push_back({"build_a64_neon_enc",
                     cc + " -std=c++23 -O3 " + os_macro + " -Isrc tests_warpcc/test_a64_neon_enc.cpp -o tests_warpcc/test_a64_neon_enc"});
    steps.push_back({"run_a64_neon_enc", "./tests_warpcc/test_a64_neon_enc"});

    std::string dp_flags = macos ? "-O3" : "-O3 -g -march=native";
    std::string nodp_flags = macos ? "-O3 -mno-dotprod" : "-O3 -g";
    steps.push_back({"build_a64_neon_dp",
                     cc + " -std=c++23 " + dp_flags + " tests_warpcc/test_a64_neon.cpp -o tests_warpcc/test_a64_neon"});
    steps.push_back({"run_a64_neon_dp", "./tests_warpcc/test_a64_neon"});
    steps.push_back({"build_a64_neon_nodp",
                     cc + " -std=c++23 " + nodp_flags + " tests_warpcc/test_a64_neon.cpp -o tests_warpcc/test_a64_neon_nodp"});
    steps.push_back({"run_a64_neon_nodp", "./tests_warpcc/test_a64_neon_nodp"});
    steps.push_back({"diff_opt_a64_neon_dp",
                     cc + " --diff-opt -std=c++23 " + (macos ? "" : "-march=native ") + "tests_warpcc/test_a64_neon.cpp < /dev/null"});
    steps.push_back({"diff_opt_a64_neon_nodp",
                     cc + " --diff-opt -std=c++23 " + (macos ? "-mno-dotprod " : "") + "tests_warpcc/test_a64_neon.cpp < /dev/null"});

    steps.push_back({"verify_a64_neon_asm",
                     "python3 -c \"import re, subprocess; d = subprocess.check_output(['"
                     + std::string(macos ? "otool', '-tv" : "objdump', '-d")
                     + "', './tests_warpcc/test_a64_neon'], text=True); "
                     + "need = ['fmla', 'smlal', 'sdot', 'udot', 'cmeq', 'bsl', 'addv', 'addp', 'shrn', 'uabd']; "
                     + "miss = [m for m in need if not re.search(r'\\t' + m + r'[.\\s]', d)]; "
                     + "assert not miss, f'missing NEON ops: {miss}'; "
                     + "dn = subprocess.check_output(['"
                     + std::string(macos ? "otool', '-tv" : "objdump', '-d")
                     + "', './tests_warpcc/test_a64_neon_nodp'], text=True); "
                     + "assert not re.search(r'\\t[su]dot[.\\s]', dn), 'unexpected dotprod in -mno-dotprod binary'; "
                     + "print('A64_NEON_ASM PASS (all 10 NEON families + v8.1 fallback verified)')\""});

    steps.push_back({"build_a64_ccmp_O3",
                     cc + " -std=c++23 -O3 " + (macos ? "" : "-g ") + "tests_warpcc/test_a64_ccmp.cpp -o tests_warpcc/test_a64_ccmp"});
    steps.push_back({"run_a64_ccmp_O3", "./tests_warpcc/test_a64_ccmp"});
    steps.push_back({"diff_opt_a64_ccmp",
                     cc + " --diff-opt -std=c++23 tests_warpcc/test_a64_ccmp.cpp < /dev/null"});
    steps.push_back({"verify_a64_ccmp_asm",
                     "python3 -c \"import re, subprocess; d = subprocess.check_output(['"
                     + std::string(macos ? "otool', '-tv" : "objdump', '-d")
                     + "', './tests_warpcc/test_a64_ccmp'], text=True); "
                     + "n = len(re.findall(r'\\tccmp\\s', d)); assert n >= 10, f'too few ccmp: {n}'; "
                     + "print(f'A64_CCMP_ASM PASS (ccmp count={n})')\""});

    // --- Piece 6: FTLC Plugins Engine & WarpDB Plugins (re, data, sql, warpdb, warpdb_schema) ---
    steps.push_back({"build_warpdb_plugins_test",
                     cc + " -std=c++23 -O3 tests_warpcc/test_warpdb_plugins.cpp -o tests_warpcc/test_warpdb_plugins"});
    steps.push_back({"run_warpdb_plugins_test",
                     "./tests_warpcc/test_warpdb_plugins " + cc});

    // --- Piece 7: Frequency-Weighted RegAlloc & -ffp-contract=on|off Scalar FMA ---
    steps.push_back({"build_a64_regfreq_fma_off",
                     cc + " -std=c++23 -O3 " + (macos ? "" : "-g ") + "tests_warpcc/test_a64_regfreq_fma.cpp -o tests_warpcc/test_a64_regfreq_fma_off"});
    steps.push_back({"run_a64_regfreq_fma_off",
                     "./tests_warpcc/test_a64_regfreq_fma_off"});
    steps.push_back({"diff_opt_a64_regfreq_fma_off",
                     cc + " --diff-opt -std=c++23 tests_warpcc/test_a64_regfreq_fma.cpp < /dev/null"});
    steps.push_back({"build_a64_regfreq_fma_on",
                     cc + " -std=c++23 -O3 -ffp-contract=on " + (macos ? "" : "-g ") + "tests_warpcc/test_a64_regfreq_fma.cpp -o tests_warpcc/test_a64_regfreq_fma_on"});
    steps.push_back({"verify_a64_fma_asm",
                     "python3 -c \"import re, subprocess; "
                     "r_off = subprocess.check_output(['./tests_warpcc/test_a64_regfreq_fma_off'], text=True); "
                     "r_on = subprocess.check_output(['./tests_warpcc/test_a64_regfreq_fma_on'], text=True); "
                     "assert 'contracted=0' in r_off and 'contracted=1' in r_on, f'unexpected: {r_off} / {r_on}'; "
                     "d = subprocess.check_output(['" + std::string(macos ? "otool', '-tv" : "objdump', '-d")
                     + "', './tests_warpcc/test_a64_regfreq_fma_on'], text=True); "
                     "need = ['fmadd', 'fmsub', 'fnmadd', 'fnmsub', 'bics']; "
                     "miss = [m for m in need if not re.search(r'\\t' + m + r'\\s', d)]; "
                     "assert not miss, f'missing A64 ops: {miss}'; "
                     "print('A64_FMA_ASM PASS (all 4 scalar FMA ops + bics + strict off parity verified)')\""});

    int passed = 0;
    for (const auto& s : steps) {
        if (run_cmd(s.cmd) != 0) {
            std::printf("SUITE FAILED at step '%s' (%d/%zu passed)\n", s.name, passed, steps.size());
            return 1;
        }
        ++passed;
    }
    std::printf("ALL %d/%zu WARPCC C++23 PERFECTION TESTS PASSED (%s)\n", passed, steps.size(), os.c_str());
    return 0;
}
