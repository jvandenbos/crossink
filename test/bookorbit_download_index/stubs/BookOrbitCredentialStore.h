#pragma once

#include <string>

class BookOrbitCredentialStore {
 public:
  std::string getBaseUrl() const { return serverUrl; }
  const std::string& getUsername() const { return username; }
  std::string username = "reader";
  const std::string& getServerUrl() const { return serverUrl; }
  std::string serverUrl = "https://books.example.test";
};

inline BookOrbitCredentialStore BOOKORBIT_STORE;
