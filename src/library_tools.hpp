#pragma once
#include "storage.hpp"
namespace ad {
class FolderImport {
public:
    fs::path directory;
    bool active=false,canceled=false;
    size_t scanned=0,files=0,created=0,duplicates=0,failed=0;
    std::vector<std::string> errors;
    std::vector<std::pair<fs::path,bool>> choices;
    void begin(const fs::path& folder);
    void step(Store& store);
    void cancel(){active=false;canceled=true;}
private:
    fs::recursive_directory_iterator cursor,end;
};
}
