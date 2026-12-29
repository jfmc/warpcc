// MIT License, see LICENSE
// Shared library for test_tailcalls.cpp: calls in tail position, calls to code addresses, asm barriers, constant tests.

using Hop = long (*)(long* w, long n, void* next);
using Work = long (*)(long, long, double);

static long key[1], table[4];
static long* leaked;

extern "C" {

// The only calls are jumps: the stack does not grow. The address of x escapes only where there are no more calls.
long hop_locals(long* w, long n, void* next) {
    long x[4] = {n, 1, 2, 3};
    if (n <= 0) {
        leaked = x;
        __asm__ volatile("" : : : "memory");
        return leaked[0] + leaked[3] + w[0];
    }
    w[0] += x[n & 3] & 1;
    return ((Hop)next)(w, n - 1, next);
}

// The results of two calls are joined before the return
long hop_joined(long* w, long n, void* next) {
    long r;
    if (n > 0) {
        if (n & 1) {
            w[1]++;
            r = ((Hop)next)(w, n - 1, next);
        } else {
            w[2]++;
            r = ((Hop)next)(w, n - 2, next);
        }
    } else {
        r = w[1] + w[2];
    }
    return r;
}

#if defined(__x86_64__)
// An asm with operands in memory does not keep the frame
long hop_asm(long* w, long n, void* next) {
    long a = n, b = 3, c = 4, d = 5, e = 6, f = 7;
    if (n <= 0) return w[3];
    if (n % 3 == 0) {
        __asm__ volatile("addq %5,%0\n\taddq %4,%1\n\taddq %3,%2\n\taddq $1,%3\n\taddq $1,%4\n\taddq $1,%5"
                         : "+r"(a), "+r"(b), "+r"(c), "+r"(d), "+r"(e), "+r"(f) : : "memory", "cc");
        w[3] += a - n + b + c + d + e + f;
    }
    return ((Hop)next)(w, n - 1, next);
}
#endif

// The callee reads a variable of the caller: it cannot be a jump
__attribute__((noinline)) long read_leaked(long i) {
    volatile long pad[8];
    for (int k = 0; k < 8; ++k) pad[k] = -1;
    return leaked[i] + pad[i] + 1;
}
long leak_and_call(long a, long b) {
    long x[3] = {a, b, a + b};
    leaked = x;
    return read_leaked(a & 1);
}
long leak_in_loop(long n) {
    long x[2] = {n, n + 1};
    long s = 0;
    for (long k = 0; k < n; ++k) {
        if (k == 1) leaked = x;
        if (k > 1) s += read_leaked(k & 1);
    }
    if (n > 2) return read_leaked(1);
    return s;
}

long call_work(void* f, long a, long b, double d) { return ((Work)f)(a, b, d); }
long call_work_twice(void* f, long a, long b, double d) {
    long r = ((Work)f)(a, b, d);
    return r * 1000 + ((Work)f)(b, a, d + 1);
}

// The limit is read in each iteration, and nothing is lost around the asm
long run_until(long* p, long* limit, long a, long b) {
    long n = 0;
    while (true) {
        __asm__ volatile("" : "+m"(*limit));
        if (n >= *limit) break;
        p[n & 3] += a;
        a += b;
        b ^= n;
        ++n;
    }
    return a + b + n;
}

static inline __attribute__((always_inline)) long set(long* r, long v) {
    if (r != nullptr && r != key) r[0] = v;
    return v * 3;
}
long distinct(long v) {
    long x[2] = {5, 6};
    long r = set(nullptr, v) + set(key, v) + set(table, v) + set(x, v);
    return r + x[0] + table[0] + key[0] + (&x[2] == table) + ((v & 0) != 0);
}
}
