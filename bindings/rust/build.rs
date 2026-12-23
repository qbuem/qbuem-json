fn main() {
    // Portable: the parser looks at run time whether the processor has AVX2 or AVX-512.
    cc::Build::new()
        .cpp(true)
        .std("c++20")
        .opt_level(3)
        .define("NDEBUG", None)
        .include("include")
        .file("csrc/qbuem_json_c.cpp")
        .warnings(false)
        .compile("qbuem_json_c");
    println!("cargo:rerun-if-changed=csrc/qbuem_json_c.cpp");
    println!("cargo:rerun-if-changed=csrc/qbuem_json_c.h");
    println!("cargo:rerun-if-changed=include/qbuem_json/qbuem_json.hpp");
}
