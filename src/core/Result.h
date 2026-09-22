// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <optional>
#include <utility>

namespace rc::core {

/// Lightweight error carrier for filesystem/operations code, so failure paths across
/// the Qt-thread boundary (worker thread -> queued signal) don't rely on exceptions.
struct Error {
    QString path;
    QString message;
};

/// Minimal Result<T, Error>. Not meant to replace exceptions everywhere -- just gives
/// filesystem/operations a way to return "this specific file failed" without throwing
/// across a QRunnable::run() boundary.
template <typename T>
class Result {
public:
    static Result ok(T value) { return Result(std::move(value), std::nullopt); }
    static Result fail(Error error) { return Result(std::nullopt, std::move(error)); }

    bool isOk() const { return m_value.has_value(); }
    const T& value() const { return *m_value; }
    const Error& error() const { return *m_error; }

private:
    Result(std::optional<T> value, std::optional<Error> error)
        : m_value(std::move(value)), m_error(std::move(error)) {}

    std::optional<T> m_value;
    std::optional<Error> m_error;
};

} // namespace rc::core
