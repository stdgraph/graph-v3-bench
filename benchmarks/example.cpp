#include <load.hxx>

int main() {
    std::filesystem::path graph = "dataset/chesapeake.mtx";
    load_file<int,float>(graph);
}