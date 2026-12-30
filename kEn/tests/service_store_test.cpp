#include <gtest/gtest.h>

#include <string>

#include <kEn/core/service_store.hpp>

namespace {

struct First {
  explicit First(std::string& log) : log_(&log) {}
  ~First() { *log_ += '1'; }
  First(const First&)            = delete;
  First& operator=(const First&) = delete;

  std::string* log_;
};

/** Asks for First while it is created and again while it is destroyed. */
struct Second {
  Second(kEn::ServiceStore& store, std::string& log)
      : store_(&store), log_(&log), first_(&store.get_or_create<First>(log)) {}
  ~Second() { *log_ += &store_->get_or_create<First>(*log_) == first_ ? '2' : '?'; }
  Second(const Second&)            = delete;
  Second& operator=(const Second&) = delete;

  kEn::ServiceStore* store_;
  std::string* log_;
  First* first_;
};

/** Creates First only while it is destroyed. */
struct Late {
  Late(kEn::ServiceStore& store, std::string& log) : store_(&store), log_(&log) {}
  ~Late() {
    *log_ += 'L';
    store_->get_or_create<First>(*log_);
  }
  Late(const Late&)            = delete;
  Late& operator=(const Late&) = delete;

  kEn::ServiceStore* store_;
  std::string* log_;
};

TEST(ServiceStore, KeepsOneObjectPerType) {
  std::string log;
  std::string ignored;
  kEn::ServiceStore store;
  const auto& first = store.get_or_create<First>(log);
  EXPECT_EQ(&store.get_or_create<First>(ignored), &first);
  EXPECT_EQ(first.log_, &log);
}

TEST(ServiceStore, DestroysServicesBeforeTheOnesTheyUse) {
  std::string log;
  {
    kEn::ServiceStore store;
    store.get_or_create<Second>(store, log);
  }
  EXPECT_EQ(log, "21");
}

TEST(ServiceStore, DestroysServicesCreatedDuringDestruction) {
  std::string log;
  {
    kEn::ServiceStore store;
    store.get_or_create<Late>(store, log);
  }
  EXPECT_EQ(log, "L1");
}

}  // namespace
