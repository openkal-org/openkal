// kal::fs::locate over this system's own directories: what it names is what the path names.
import std;
import openkal.fs;
import openkal.types;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;

namespace {

kal::fs::located locate(std::string_view path) { return kal::fs::locate(path.data(), path.size()); }

// What openkal finds at a path, through the directory that holds it.
kal_node_info found(std::string_view path) {
    const auto at = locate(path);
    const auto rest = at.rest == path.size() ? std::string_view{"."} : path.substr(at.rest);
    kal_node_info info = kal::fs::info_for_caller();
    kal_fs_info(at.base, rest.data(), rest.size(), 0, kal::fs::field::all, &info);
    return info;
}

UTest a_path{"a_path_is_found_beneath_the_directory_whose_name_holds_it", [] {
    const auto dir = temp_dir();
    std::ofstream{dir / "file"} << "four";
    const auto text = (dir / "file").generic_string();
    expect(fatal(locate(text).base.h != 0));
    expect(found(text).kind == kal_node_file && found(text).size == 4);
    expect(found(dir.generic_string()).kind == kal_node_directory);
    // A name that only begins like it is another.
    expect(found(text + "s").kind == kal_node_absent);
}};

UTest itself{"a_directory_the_program_holds_is_found_as_itself", [] {
    for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
        std::array<char, 4096> name{};
        kal_dir d{};
        kal_uintptr n = 0;
        if (kal_fs_preopen(i, &d, name.data(), name.size(), &n) != kal_ok || n < 2 || n > name.size()) continue;
        if (name[0] != '/' && name[1] != ':') continue;    // `.': where it was started
        const auto at = locate({name.data(), n});
        expect(at.base.h != 0 && at.rest == n) << std::string_view(name.data(), n);
    }
}};

UTest beneath{"a_path_without_a_root_is_beneath_where_the_program_was_started", [] {
    const auto at = locate("a/b");
    expect(at.base.h == kal::fs::working().h && at.rest == 0);
}};

}  // namespace
