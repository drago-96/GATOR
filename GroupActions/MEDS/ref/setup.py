import os

from setuptools import setup, Extension
import pybind11

PARAM = os.environ.get("MEDS_PARAM", "MEDS9923")
OBJDIR = os.environ.get("MEDS_OBJDIR", f"build/{PARAM}")
OPENSSL_ROOT_DIR = os.environ.get("OPENSSL_ROOT_DIR") or os.environ.get("OPENSSL_DIR") or ""
BUILD_TYPE = os.environ.get("MEDS_BUILD_TYPE", "Release")
OPT_FLAGS = ["-g", "-DDEBUG"] if BUILD_TYPE == "Debug" else ["-O3", "-DNDEBUG"]

meds_objects = [
    f"{OBJDIR}/util.o",
    f"{OBJDIR}/fips202.o",
    f"{OBJDIR}/matrixmod.o",
    f"{OBJDIR}/randombytes.o",
]

ext_modules = [
    Extension(
        "meds_action_py",
        sources=[
            "../MEDSBindings.cpp",
            "../MEDSAction.cpp",
        ],
        extra_objects=meds_objects,
        include_dirs=[
            ".",
            "..",
            "../..",
            OBJDIR,
            pybind11.get_include(),
        ] + ([f"{OPENSSL_ROOT_DIR}/include"] if OPENSSL_ROOT_DIR else []),
        library_dirs=([f"{OPENSSL_ROOT_DIR}/lib"] if OPENSSL_ROOT_DIR else []),
        libraries=[
            "ssl",
            "crypto",
        ],
        extra_compile_args=OPT_FLAGS + [
            "-Wall",
            f"-D{PARAM}",
            "-std=c++17",
        ],
        language="c++",
    )
]

setup(
    name="meds_action_py",
    version="0.1",
    ext_modules=ext_modules,
)
