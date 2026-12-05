#pragma once
#include <QString>
#include <functional>

namespace wnusb {

template <class T>
struct Result {
    bool ok = false;
    QString error; // user-facing, includes hints
    T value{};

    static Result success(T v) { Result r; r.ok = true; r.value = std::move(v); return r; }
    static Result failure(QString e) { Result r; r.error = std::move(e); return r; }
};

struct Unit {};
using Outcome = Result<Unit>;

template <class T>
using Callback = std::function<void(const Result<T> &)>;

} // namespace wnusb
