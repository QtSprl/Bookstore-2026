#include "bookstore.hpp"
#include <iostream>

int main() {
    std::ios::sync_with_stdio(false);
    // std::cin.tie(nullptr);
    Bookstore bookstore;
    bookstore.run(std::cin, std::cout);
    return 0;
}