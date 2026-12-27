#pragma once

#include <string>

class Epub {
 public:
  enum class XLocationLoadMode { Skip };
  explicit Epub(const std::string& path, const char* = "") : path_(path) {}
  bool load(bool, bool, XLocationLoadMode) { return true; }
  void clearCache() {}
  int getSpineItemsCount() const { return 1; }
  struct Item {
    std::string href;
  };
  Item getSpineItem(int) const { return {"chapter.xhtml"}; }
  const std::string& getPath() const { return path_; }

 private:
  std::string path_;
};
