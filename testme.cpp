#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <utility>
#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

// [.....V
//       \
// [.....V^
//




// to create a list, define your type T with payload, and derive T from
// linked_list_links. Thus T will contain the proper flink and blink
// You can make it a member of multiple lists by inheriting multiple times
// from linked_list_links<different_tag_for_each_inheritance>

template <typename tag = void>
struct linked_list_links {
  // uninitialized by default
  linked_list_links() = default;
  // can become movable but we don't yet need to
  linked_list_links *flink_;
  linked_list_links *blink_;

  void insert_other_before_me(linked_list_links &other)
  {
    other.flink_ = this;
    other.blink_ = blink_;
    blink_->flink_ = &other;
    blink_ = &other;
  }

  void insert_other_after_me(linked_list_links &other)
  {
    other.blink_ = this;
    other.flink_ = flink_;
    flink_->blink_ = &other;
    flink_ = &other;
  }

  void extract()
  {
    linked_list_links *prev = blink_;
    linked_list_links *next = flink_;
    prev->flink_ = next;
    next->blink_ = prev;
  }

  bool alone() const
  {
    return (flink_ == this);
  }
};

template <typename tag>
struct linked_list_head {
  linked_list_links<tag> links_; // this is the only data member

  linked_list_head() { links_.flink_ = links_.blink_ = &links_; }

  linked_list_links<tag> *first() { return links_.flink_; }
  linked_list_links<tag> *last() { return links_.blink_; }

  void insert_head(linked_list_links<tag> &element)
  {
    return links_.insert_other_after_me(element);
  }

  void insert_tail(linked_list_links<tag> &element)
  {
    return links_.insert_other_before_me(element);
  }

  bool empty() const
  {
    return links_.alone();
  }
};

#include <string_view>

void vec(const std::vector<int> &);

struct foo {
  int i;
  void testme(char *param)
  {
    std::string_view v(param);
    auto found_slash = v.find_first_of('/');
    vec({});

  }
};



template <typename /*key*/ KT, typename /*value*/ VT, typename /*compare*/ CT, typename /*hasher*/ HT>
struct lru_list {

  struct lru_links {};
  struct bucket_links {};

  // this list stores nodes in (inverted) LRU order. First is freshest, last is
  // least recently used. This order changes as the entries are used
  linked_list_head<lru_links> nodes_;

  // LRU list will throw away nodes upon reaching capacity.
  // we will have 2x as many hash table buckets as there is capacity
  // so that collisions are (relatively) infrequent. Collisions will happen,
  // birthday paradox hints at average 0.5 collisions with 23 elements in
  // 356 buckets
  const size_t capacity_;
  size_t n_buckets() const { return 2 * capacity_ ; }

  // used size
  size_t size_;
  size_t size() const {return size_;}

  // each node participates in two lists:
  // - LRU list of nodes whose head is stored in lru_list::nodes_
  // - circular headless list of hash table buckets' nodes, which is pointed
  // to by elements of lru_list::hash_table_buckets_
  struct lru_list_node : public linked_list_links<lru_links>, public linked_list_links<bucket_links> {
    std::pair<KT, VT> kv_;
    const size_t hash_value_;

    // shortcuts for casts:
    linked_list_links<lru_links> *as_lru_links() { return this; }
    linked_list_links<bucket_links> *as_bucket_links() { return this; }

    template<typename U, typename V> lru_list_node(U k, V v) : kv_(k, v), hash_value_(HT()(k))
    {
      // base types' links remain uninitialized
    }
  };

  linked_list_links<bucket_links> **hash_table_buckets_;
  lru_list(size_t cap)
  : capacity_(cap),
    size_(0),
    hash_table_buckets_(new linked_list_links<bucket_links>*[n_buckets()])
  {
    std::fill_n(hash_table_buckets_, n_buckets(), nullptr);
  }

  void unsplice(lru_list_node *node)
  {
    // 1. LRU
    node->as_lru_links()->extract();
    // 2. Bucket
    const size_t index = node->hash_value_ % n_buckets();
    linked_list_links<bucket_links> *links = node->as_bucket_links();
    if (!links->alone()) {
      // there is a neighbor. Hash bucket remains not empty. No matter if the
      // hash bucker pointed to the element we are removing, or to something
      // else, it is safe to point the hash bucket at the remaining neighbor
      hash_table_buckets_[index] = links->flink_;
      links->extract();
    } else {
      // we don't have a neighbor therefore the bucket is now empty
      hash_table_buckets_[index] = nullptr;
    }
  }

  struct iterator {
    linked_list_links<lru_links> *pointer;
    iterator & operator++()
    {
      pointer = pointer->flink_;
      return *this;
    }
    bool operator != (const iterator &other) const
    {
      return other.pointer != this->pointer;
    }

    std::pair<KT, VT> & operator*()
    {
      lru_list_node *node = static_cast<lru_list_node *>(pointer);
      return node->kv_;
    }
  };

  iterator begin()
  {
    return { nodes_.first() };
  };

  iterator end()
  {
    return { &nodes_.links_ };
  }

  iterator find(KT k)
  {
    size_t hash = HT()(k);
    size_t index = hash % n_buckets();
    if (hash_table_buckets_[index] == nullptr) {
      return end();
    }
    linked_list_links<bucket_links> *li = hash_table_buckets_[index];
    do {
      lru_list_node *candidate = static_cast<lru_list_node *>(li);
      if ((hash == candidate->hash_value_) && CT()(candidate->kv_.first, k)) {
        // match
        return { candidate->as_lru_links() };
      }
      li = li->flink_;
    } while (li != hash_table_buckets_[index]);
    return end();
  }

  // KT is Key Type
  // VT ios Value Type
  void insert(KT k, VT v)
  {
    // do we have to throw away an old node?
    if (size_ == capacity_) {
      lru_list_node *oldest = static_cast<lru_list_node *>(nodes_.last());
      unsplice(oldest);
      delete oldest;
    } else {
      ++size_;
    }

    lru_list_node *node = new lru_list_node(k, v);
    nodes_.insert_head(*node);

    size_t index = node->hash_value_ % n_buckets();
    linked_list_links<bucket_links> *links = node->as_bucket_links();
    if (hash_table_buckets_[index]) {
      // since there already are elements in this bucket, we should splice the
      // new element somewhere, for example immediately after first.
      hash_table_buckets_[index]->insert_other_after_me(*links);
    } else {
      // nothing there yet. Init our node as a circular linked list
      links->flink_ = links;
      links->blink_ = links;
      // and point bucket at our freshly created quasi-list
      hash_table_buckets_[index] = links;
    }
  }

  void use(lru_list_node &element)
  {
    element.as_lru_links().extract();
    nodes_.insert_head(element);
  }

  void dump()
  {
    std::map<int, int> histo;
    for (int i = 0; i < n_buckets(); ++i) {
      if (hash_table_buckets_[i] == nullptr) {
        histo[0]++;
        continue;
      }
      linked_list_links<bucket_links> *p = hash_table_buckets_[i];
      int counter = 1;
      for (
        linked_list_links<bucket_links> *p = hash_table_buckets_[i]->flink_;
        p != hash_table_buckets_[i];
        p = p->flink_, ++counter);
      histo[counter]++;
    }
    for (auto kv : histo) {
      printf("%d elements in %d buckets\n", kv.first, kv.second);
    }
  }
};

struct compare {
  bool operator()(int lhs, int rhs) const {return lhs == rhs; }
};

uint64_t
FNVHash64(uint64_t val) {
  uint64_t hashval = 0xcbf29ce484222325uLL;
  for (int32_t i = 0; i < 8; i++) {
    long octet = val & 0xff;
    val = val >> 8;
    hashval = hashval ^ octet;
    hashval = hashval * 0x100000001b3uLL;
  }
  return hashval;
}

#include <unordered_map>
struct hash {
  size_t operator()(int val) {
    size_t placeholder = 0x1234'5678'1234'5678;
    memcpy(&placeholder, &val, 4);
    return FNVHash64(placeholder) ^ (((long)val)<<32);
  }
};


int main()
{
  lru_list<int, int, compare, hash> foo(128);
  for (int i = 0; i < 300; ++i) foo.insert(i, 2 * i);

  for (auto kv : foo) {
    printf("%d %d\n", kv.first, kv.second);
  }
  for (int i = 0; i < 300; ++i) {
    auto found = foo.find(i);
    if (!(found != foo.end())) {
      printf("%d not found\n", i);
      continue;
    }
    printf("found [%d] = %d\n", (*found).first, (*found).second);
  }
  foo.dump();
}