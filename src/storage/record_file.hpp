#pragma once
#include <fstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <limits>

template<class T>
class RecordFile {
    static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

    std::fstream f;
    int n = 0;

    static std::streamoff offset(int i) {
        return std::streamoff(i) * std::streamoff(sizeof(T));
    }

public: 
    explicit RecordFile(const std::string& name) {
        std::ofstream create(name, std::ios::binary | std::ios::app);
        create.close();
        if (!create) throw std::runtime_error("cannot create" + name);

        f.open(name, std::ios::in | std::ios::out | std::ios::binary);
        f.exceptions(std::ios::failbit | std::ios::badbit);

        f.seekg(0, std::ios::end);
        const std::streamoff bytes = f.tellg();
        const std::streamoff width = std::streamoff(sizeof(T));
        if (bytes < 0 || width == 0 || bytes % width != 0 || bytes / width > std::numeric_limits<int>::max())
            throw std::runtime_error("bad record file: " + name);
        n = static_cast<int>(bytes / width);
    }

    int size() { return n; }

    // 从文件中读入
    void read(int i, T& x) {
        if (i < 0 || i >= n) throw std::out_of_range("read id");
        f.seekg(offset(i));
        f.read(reinterpret_cast<char *>(&x), sizeof(T));
    }

    // 写入文件
    void write(int i, const T& x) {
        if (i < 0 || i > n || i == std::numeric_limits<int>::max()) throw std::out_of_range("write id");
        f.seekp(offset(i));
        f.write(reinterpret_cast<const char *>(&x), sizeof(T));
        if (i == n) ++n;
    }

    int append(const T& x) {
        int id = n;
        write(id, x);
        return id;
    }
};