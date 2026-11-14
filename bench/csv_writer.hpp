// bench/csv_writer.hpp -- tiny CSV writer; one file per experiment, header written once.
//
// Format rules (deliberately minimal, no quoting):
//   * fields are separated by ',' and rows end with '\n';
//   * no field may contain a comma or a newline (all our columns are numbers or short tokens);
//   * every row must have exactly as many fields as the header -- a mismatch throws
//     std::logic_error instead of silently producing a ragged file;
//   * seeds are written as unsigned decimal ("%llu" with an unsigned long long cast).
//
// Errors are reported with exceptions (std::runtime_error for I/O, std::logic_error for a
// malformed row) so that they can be tested; the runner turns them into a non-zero exit code.
#pragma once
#include <cstdarg>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace bench {

class CsvWriter {
public:
    CsvWriter(const std::string& path, const std::string& header) : path_(path) {
        f_ = std::fopen(path.c_str(), "w");
        if (!f_) throw std::runtime_error("cannot open " + path + " for writing");
        columns_ = count_fields(header);
        try {
            write_line(header);
        } catch (...) {
            std::fclose(f_);  // the destructor does not run for a half-constructed object
            f_ = nullptr;
            throw;
        }
    }
    ~CsvWriter() {
        // Destructors must not throw; callers that care about a failed flush call close().
        if (f_) std::fclose(f_);
    }
    CsvWriter(const CsvWriter&) = delete;
    CsvWriter& operator=(const CsvWriter&) = delete;

    size_t columns() const { return columns_; }
    size_t rows() const { return rows_; }  // data rows written so far (header excluded)

    // printf-style row; the caller supplies the commas. The format string is checked against the
    // arguments at compile time (GCC/Clang) and the number of fields is checked at run time.
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 2, 3)))
#endif
    void row(const char* fmt, ...) {
        char buf[1024];
        va_list ap;
        va_start(ap, fmt);
        int len = std::vsnprintf(buf, sizeof buf, fmt, ap);
        va_end(ap);
        if (len < 0 || static_cast<size_t>(len) >= sizeof buf)
            throw std::logic_error("CSV row is malformed or longer than " + std::to_string(sizeof buf - 1) +
                                   " characters");
        std::string line(buf, static_cast<size_t>(len));
        size_t got = count_fields(line);
        if (got != columns_)
            throw std::logic_error("CSV row has " + std::to_string(got) + " fields but the header of " + path_ +
                                   " has " + std::to_string(columns_) + ": " + line);
        write_line(line);
        ++rows_;
    }

    // Flush and close; throws if any write failed (full disk, ...). Safe to call more than once.
    void close() {
        if (!f_) return;
        bool bad = std::ferror(f_) != 0;
        if (std::fclose(f_) != 0) bad = true;
        f_ = nullptr;
        if (bad) throw std::runtime_error("write error on " + path_);
    }

    static size_t count_fields(const std::string& line) {
        size_t n = 1;
        for (char c : line) n += (c == ',');
        return n;
    }

private:
    void write_line(const std::string& line) {
        if (std::fputs(line.c_str(), f_) == EOF || std::fputc('\n', f_) == EOF)
            throw std::runtime_error("write error on " + path_);
    }

    std::string path_;
    std::FILE* f_ = nullptr;
    size_t columns_ = 0;
    size_t rows_ = 0;
};

}  // namespace bench
