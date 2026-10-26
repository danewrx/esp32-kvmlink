# Keep catalogue fixtures independent of the test runner's working directory.
from pathlib import Path

Import("env")

catalog = Path(env.subst("$PROJECT_DIR")).parent / "catalog"
env.Append(CPPDEFINES=[("KVM_TEST_CATALOG_DIR", env.StringifyMacro(str(catalog)))])
