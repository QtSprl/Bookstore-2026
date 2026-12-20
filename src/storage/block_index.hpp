#pragma once

#include "record_file.hpp"
#include <algorithm>
#include <stdexcept>
#include <string>

template<class Key, class Value, int CAP = 320>
class BlockIndex {
    static_assert(CAP >= 2, "CAP must be at least 2");
    struct Entry { 
        Key key; Value value; 
        
        bool operator<(const Key& rhs) const {
            return key < rhs;
        }
    };
    struct Block { int n; Entry a[CAP + 1]; };
    struct Slot { Key last; int id; };

    RecordFile<Slot> dir;
    RecordFile<Block> data;

    // 统计块数
    int count() {
        Slot h;
        dir.read(0, h);
        return h.id;
    }

    void setCount(int n) {
        Slot h{};
        h.id = n;
        dir.write(0, h);
    }

    // 根据 key 查找索引
    int locate(const Key& k, int n) {
        int l = 1, r = n + 1;
        while (l < r) {
            int mid = (l + r) >> 1;
            Slot s; dir.read(mid, s);
            if (s.last < k) l = mid + 1;
            else r = mid;
        }
        return l;
    }

    // 根据索引定位到对应的 Block，返回块编号（便于后续读写）
    int load(int i, Block& b) {
        Slot s; dir.read(i, s);
        data.read(s.id, b);
        if (b.n <= 0 || b.n > CAP) throw std::runtime_error("bad block size");
        return s.id;
    }

    // 在 Block 中查找 Key 
    static int lower(const Block& b, const Key& k) {
        auto p = std::lower_bound(b.a, b.a + b.n, k);
        return static_cast<int>(p - b.a);
    }

    static bool hit(const Block& b, int p, const Key& k) {
        return p < b.n && !(k < b.a[p].key);
    }

    void save(int i, int id, const Block& b) {
        data.write(id, b);
        dir.write(i, Slot{b.a[b.n - 1].key, id});
    }

    // 分配块空间（利用已有的空块）
    int allocate(int n) {
        if (dir.size() > n + 1) {
            Slot spare; dir.read(n + 1, spare);
            return spare.id;
        }
        return data.size();
    }

    // 移除空索引
    void drop(int i, int n) {
        Slot old, tmp;
        dir.read(i, old);
        for (int j = i; j < n; j ++ ) {
            dir.read(j + 1, tmp);
            dir.write(j, tmp);
        }
        dir.write(n, old);
        setCount(n - 1);
    }

public: 
    explicit BlockIndex(const std::string& base) : dir(base + ".idx"), data(base + ".dat") {
        if (dir.size() == 0 && data.size() == 0) setCount(0);
        if (dir.size() == 0 || dir.size() - 1 != data.size() || count() < 0 || count() > data.size())
            throw std::runtime_error("inconsistent index: " + base);
    }

    // 按 Key 查找，找到 Value 最小的一个
    bool find(const Key& k, Value& out) {
        int n = count(), i = locate(k, n);
        if (i > n) return false;
        Block b; load(i, b);
        int p = lower(b, k);
        if (!hit(b, p, k)) return false;
        out = b.a[p].value;
        return true;
    }

    bool insert(const Key& k, const Value& v) {
        int n = count();
        Block b{};
        if (n == 0) {
            b.a[0] = {k, v};
            b.n = 1;
            save(1, allocate(0), b);
            setCount(1);
            return true;
        }
        int i = std::min(n, locate(k, n));
        int id = load(i, b);
        int p = lower(b, k);
        if (hit(b, p, k)) return false;
        std::copy_backward(b.a + p, b.a + b.n, b.a + b.n + 1);
        b.a[p] = Entry{k, v};
        if (++b.n <= CAP) {
            save(i, id, b);
            return true;
        }

        Block right{};
        int cut = b.n / 2;
        right.n = b.n - cut;
        std::copy(b.a + cut, b.a + b.n, right.a);
        b.n = cut;
        int newId = allocate(n);
        for (int j = n; j > i; j -- ) {
            Slot tmp;
            dir.read(j, tmp);
            dir.write(j + 1, tmp);
        }
        save(i, id, b);
        save(i + 1, newId, right);
        setCount(n + 1);
        return true;
    }

    bool update(const Key& k, const Value& v) {
        int n = count(), i = locate(k, n);
        if (i > n) return false;
        Block b;
        int id = load(i, b);
        int p = lower(b, k);
        if (!hit(b, p, k)) return false;
        b.a[p].value = v;
        data.write(id, b);
        return true;
    }

    bool erase(const Key& k) {
        int n = count(), i = locate(k, n);
        if (i > n) return false;
        Block b;
        int id = load(i, b);
        int p = lower(b, k);
        if (!hit(b, p, k)) return false;
        std::copy(b.a + p + 1, b.a + b.n, b.a + p);
        if (--b.n == 0) {
            drop(i, n);
            return true;
        }

        if (i < n && b.n <= CAP / 2) {
            Block r; load(i + 1, r);
            if (b.n + r.n <= CAP) {
                std::copy(r.a, r.a + r.n, b.a + b.n);
                b.n += r.n;
                drop(i + 1, n);
            }
        }
        save(i, id, b);
        return true;
    }

    template<class Visitor>
    void scanFrom(const Key& first, Visitor visit) {
        int n = count(), start = locate(first, n);
        for (int i = start; i <= n; ++i) {
            Block b; load(i, b);
            int p = (i == start ? lower(b, first) : 0);
            for ( ; p < b.n; ++p) {
                const Entry& e = b.a[p];
                if (!visit(e.key, e.value)) return;
            }
        }
    }
};