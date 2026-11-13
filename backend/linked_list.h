#pragma once
#include <cstddef>
#include <memory>
#include <utility>

// Small singly linked list used to assemble patient search results in C++.
template <typename T>
class SinglyLinkedList {
    struct Node {
        T value;
        std::unique_ptr<Node> next;
        explicit Node(T item) : value(std::move(item)) {}
    };
public:
    SinglyLinkedList() = default;
    SinglyLinkedList(const SinglyLinkedList&) = delete;
    SinglyLinkedList& operator=(const SinglyLinkedList&) = delete;
    void append(T value) {
        auto node = std::make_unique<Node>(std::move(value));
        Node* raw = node.get();
        if (tail_) tail_->next = std::move(node);
        else head_ = std::move(node);
        tail_ = raw;
        ++size_;
    }
    template <typename Fn>
    void forEach(Fn fn) const {
        for (Node* node = head_.get(); node; node = node->next.get()) fn(node->value);
    }
    std::size_t size() const noexcept { return size_; }
private:
    std::unique_ptr<Node> head_;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;
};
