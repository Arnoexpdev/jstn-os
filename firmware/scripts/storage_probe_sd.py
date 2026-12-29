from pathlib import Path

Import("env")


def adapt_sd_source(build_env, node):
    """Apply the SPI ACMD41 argument fix to the pinned SD probe and Maps builds."""
    original = Path(node.srcnode().get_abspath())
    text = original.read_text(encoding="utf-8")
    old = "APP_OP_COND, 0x40100000, NULL"
    if text.count(old) != 1:
        raise RuntimeError("Recheck the storage probe ACMD41 workaround for this Arduino SDK")
    notice = "// Modified by Atlas OS to use 0x40000000 for the SPI ACMD41 argument.\n"
    updated = notice + text.replace(old, "APP_OP_COND, 0x40000000, NULL")
    generated = Path(build_env.subst("$BUILD_DIR")) / "storage_probe_sd" / original.name
    generated.parent.mkdir(parents=True, exist_ok=True)
    if not generated.exists() or generated.read_text(encoding="utf-8") != updated:
        generated.write_text(updated, encoding="utf-8")
    return build_env.File(str(generated))


env.AddBuildMiddleware(adapt_sd_source, "*/libraries/SD/src/sd_diskio.cpp")
