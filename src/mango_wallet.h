#pragma once
#include <cstdint>
namespace mango {
struct Debit {
    int64_t from = 0, amount = 0;
    double expires = 0.;
    void cancel() { *this = {}; }
    bool confirm(int64_t balance, int64_t requested, double now, int64_t cap) {
        if (balance > cap || requested < 1 || requested >= balance) { cancel(); return false; }
        if (now < expires && balance == from && requested == amount) { cancel(); return true; }
        from = balance; amount = requested; expires = now + 4.;
        return false;
    }
};
}