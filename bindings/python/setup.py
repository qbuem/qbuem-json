from setuptools import Extension, setup

# Portable: the parser looks at run time whether the processor has AVX2 or AVX-512.
setup(
    ext_modules=[
        Extension(
            "qbuem_json._native",
            ["src/qbuem_json/native.cpp"],
            include_dirs=["include"],
            depends=["include/qbuem_json/qbuem_json.hpp"],
            language="c++",
            extra_compile_args=["-std=c++20", "-O3", "-DNDEBUG", "-fvisibility=hidden"],
        )
    ]
)
