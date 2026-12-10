# Передає include-шляхи фреймворку та бібліотек як -isystem, щоб суворі
# попередження (build_src_flags) не спрацьовували на чужих заголовках.
import os

Import("projenv")

src_dirs = [
    os.path.normcase(os.path.abspath(projenv.subst(d)))
    for d in ("$PROJECT_SRC_DIR", "$PROJECT_INCLUDE_DIR")
]


def is_own(path):
    path = os.path.normcase(os.path.abspath(path))
    return any(path == d or path.startswith(d + os.sep) for d in src_dirs)


own, external = [], []
for p in projenv.get("CPPPATH", []):
    resolved = projenv.subst(str(p))
    (own if is_own(resolved) else external).append(p)

projenv.Replace(CPPPATH=own)
for p in external:
    projenv.Append(CCFLAGS=["-isystem", projenv.subst(str(p))])
