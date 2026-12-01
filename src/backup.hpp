#pragma once
#include "storage.hpp"
#include <atomic>
namespace ad {
struct BackupProgress{std::atomic<unsigned> done{0},total{0};};
struct BackupResult{bool restored=false;std::string message;};
BackupResult exportBackup(const fs::path& root,const fs::path& output,BackupProgress&);
BackupResult restoreBackup(const fs::path& root,const fs::path& archive,BackupProgress&);
}
