// MIT License, see LICENSE
// Loads libtailcalls (compiled with warpcc) from a program of another compiler, and gives it code addresses.

#include <cstdio>
#include <dlfcn.h>

extern "C" long work(long a, long b, double d) { return a * 100 + b * 10 + long(d); }

int fails = 0;
static void check(const char* what, long got, long want) {
    if (got == want) return;
    std::printf("[FAIL] %s: %ld, expected %ld\n", what, got, want);
    ++fails;
}

int main(int argc, char** argv) {
    void* lib = dlopen(argc > 1 ? argv[1] : "./tests_warpcc/libtailcalls.so", RTLD_NOW);
    if (!lib) return std::printf("%s\n", dlerror()), 1;
    using Hop = long (*)(long*, long, void*);
    constexpr long deep = 5000000;
    {
        long w[4] = {};
        void* f = dlsym(lib, "hop_locals");
        long ones = 0; // (x[n & 3] is n, 1, 2, 3)
        for (long n = deep; n > 0; --n) ones += (n & 3) == 1 || (n & 3) == 3;
        check("hop_locals", ((Hop)f)(w, deep, f), 3 + ones);
    }
    {
        long w[4] = {};
        void* f = dlsym(lib, "hop_joined");
        check("hop_joined", ((Hop)f)(w, deep + 1, f), 1 + deep / 2);
    }
    if (void* f = dlsym(lib, "hop_asm")) {
        long w[4] = {};
        // (a - n = 7, b = 9, c = 9, d = 6, e = 7, f = 8)
        check("hop_asm", ((Hop)f)(w, deep, f), deep / 3 * 46);
    }
    auto two = [&](const char* n) { return (long (*)(long, long))dlsym(lib, n); };
    check("leak_and_call", two("leak_and_call")(7, 8), 8);
    check("leak_and_call", two("leak_and_call")(6, 8), 6);
    auto one = [&](const char* n) { return (long (*)(long))dlsym(lib, n); };
    check("leak_in_loop", one("leak_in_loop")(2), 0);
    check("leak_in_loop", one("leak_in_loop")(9), 10);
    auto call = [&](const char* n) { return (long (*)(void*, long, long, double))dlsym(lib, n); };
    check("call_work", call("call_work")((void*)work, 1, 2, 3.5), 123);
    check("call_work_twice", call("call_work_twice")((void*)work, 1, 2, 3.5), 123214);
    // (only for FTLC: a call to a null pointer returns 0)
    check("call_work of 0", call("call_work")(nullptr, 1, 2, 3.5), 0);
    check("call_work_twice of 0", call("call_work_twice")(nullptr, 1, 2, 3.5), 0);
    {
        long p[4] = {}, limit = 10, a = 3, b = 5, q[4] = {}, n = 0;
        for (; n < 10; ++n) q[n & 3] += a, a += b, b ^= n;
        long r = ((long (*)(long*, long*, long, long))dlsym(lib, "run_until"))(p, &limit, 3, 5);
        check("run_until", r, a + b + n);
        for (int k = 0; k < 4; ++k) check("run_until", p[k], q[k]);
    }
    check("distinct", one("distinct")(4), 12 * 4 + 4 + 4);
    if (!fails) std::printf("TAILCALLS PASS\n");
    return fails != 0;
}
