"""Сборка пакета. Cython-ускоритель собирается, если Cython доступен.

Метаданные живут в pyproject.toml — здесь только расширение.
"""

import os

from setuptools import Extension, setup

PYX = os.path.join("native", "blackengine.pyx")


def ext_modules():
    """Cython -> C -> .so, если есть чем собирать; иначе пакет остаётся чистым Python."""
    if os.path.exists(PYX):
        try:
            from Cython.Build import cythonize
        except ImportError:
            cythonize = None
        if cythonize is not None:
            return cythonize(
                [Extension("blackengine", [PYX, "native/render.c"], include_dirs=["native"], extra_compile_args=["-O3", "-funroll-loops"])],
                language_level=3,
                quiet=True,
            )
    print("Cython недоступен: собираю без ускорителя (останется то же C-ядро через ctypes)")
    return []


setup(ext_modules=ext_modules())
