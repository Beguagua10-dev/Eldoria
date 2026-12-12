#!/usr/bin/env python3
"""Prepare a temporary Xcode app project using the separately pinned raylib iOS backend."""
from __future__ import annotations

import argparse
import hashlib
import re
import shutil
from pathlib import Path


def object_id(label: str) -> str:
    return hashlib.sha1(label.encode("utf-8")).hexdigest()[:24].upper()


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo-root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--raylib-root", type=Path, required=True)
    args = parser.parse_args()

    repo = args.repo_root.resolve()
    raylib = args.raylib_root.resolve()
    project_dir = raylib / "projects" / "Xcode26"
    pbxproj = project_dir / "raylib.xcodeproj" / "project.pbxproj"
    if not pbxproj.is_file():
        raise SystemExit(f"Projeto Xcode não encontrado: {pbxproj}")

    shutil.copy2(repo / "src" / "main.c", project_dir / "main.c")
    shutil.copytree(repo / "assets", project_dir / "assets", dirs_exist_ok=True)

    text = pbxproj.read_text()
    absolute_backend = re.compile(
        r'(7EBA69422F0D2F0000831340 /\* rcore_ios\.c \*/ = \{[^\n]*path = )"[^"]+";(?:\s*)sourceTree = "<absolute>";'
    )
    text, count = absolute_backend.subn(r'\1../../../src/platforms/rcore_ios.c; sourceTree = "<group>";', text)
    if count != 1:
        raise SystemExit(f"Esperava um caminho absoluto de rcore_ios.c; encontrados: {count}")

    source_files = [
        ("net", "../../../../src/net.c"),
        ("combat", "../../../../src/combat.c"),
        ("ne_core", "../../../../src/next_engine/ne_core.c"),
        ("ne_physics", "../../../../src/next_engine/ne_physics.c"),
        ("ne_render", "../../../../src/next_engine/ne_render.c"),
    ]
    build_records = []
    reference_records = []
    source_build_ids = []
    group_reference_ids = []
    for key, path in source_files:
        bid = object_id(f"eldoria-ios-build-{key}")
        rid = object_id(f"eldoria-ios-ref-{key}")
        filename = Path(path).name
        label = f"Eldoria {filename}"
        build_records.append(
            f'\t\t{bid} /* {label} in Sources */ = {{isa = PBXBuildFile; fileRef = {rid} /* {label} */; }};\n'
        )
        reference_records.append(
            f'\t\t{rid} /* {label} */ = {{isa = PBXFileReference; lastKnownFileType = sourcecode.c.c; path = {path}; sourceTree = "<group>"; }};\n'
        )
        source_build_ids.append(f'\t\t\t\t{bid} /* {label} in Sources */,\n')
        group_reference_ids.append(f'\t\t\t\t{rid} /* {label} */,\n')

    assets_build_id = object_id("eldoria-ios-build-assets")
    assets_ref_id = object_id("eldoria-ios-ref-assets")
    build_records.append(
        f'\t\t{assets_build_id} /* Eldoria assets in Resources */ = {{isa = PBXBuildFile; fileRef = {assets_ref_id} /* Eldoria assets */; }};\n'
    )
    reference_records.append(
        f'\t\t{assets_ref_id} /* Eldoria assets */ = {{isa = PBXFileReference; lastKnownFileType = folder; path = assets; sourceTree = "<group>"; }};\n'
    )
    group_reference_ids.append(f'\t\t\t\t{assets_ref_id} /* Eldoria assets */,\n')

    text = text.replace("/* Begin PBXBuildFile section */\n", "/* Begin PBXBuildFile section */\n" + "".join(build_records), 1)
    text = text.replace("/* Begin PBXFileReference section */\n", "/* Begin PBXFileReference section */\n" + "".join(reference_records), 1)

    root_pos = text.index("1B16D8EE2BAEDBEA001FD5E0 = {")
    children_match = re.search(r"(?m)^\t+children = \(\n", text[root_pos:])
    if children_match is None:
        raise SystemExit("Não foi possível localizar a lista children do grupo raiz")
    children_pos = root_pos + children_match.end()
    text = text[:children_pos] + "".join(group_reference_ids) + text[children_pos:]

    sources_marker = "1BF3FCBF2BAF1BC900D3B043 /* Sources */ = {"
    sources_pos = text.index(sources_marker)
    source_files_match = re.search(r"(?m)^\t+files = \(\n", text[sources_pos:])
    if source_files_match is None:
        raise SystemExit("Não foi possível localizar a lista files da fase Sources")
    source_files_pos = sources_pos + source_files_match.end()
    text = text[:source_files_pos] + "".join(source_build_ids) + text[source_files_pos:]

    resources_marker = "1BF3FCC12BAF1BC900D3B043 /* Resources */ = {"
    resources_pos = text.index(resources_marker)
    resources_files_match = re.search(r"(?m)^\t+files = \(\n", text[resources_pos:])
    if resources_files_match is None:
        raise SystemExit("Não foi possível localizar a lista files da fase Resources")
    resources_files_pos = resources_pos + resources_files_match.end()
    text = text[:resources_files_pos] + f'\t\t\t\t{assets_build_id} /* Eldoria assets in Resources */,\n' + text[resources_files_pos:]

    text = text.replace(
        'USER_HEADER_SEARCH_PATHS = "$(PROJECT_DIR)/../../src";',
        'USER_HEADER_SEARCH_PATHS = ("$(PROJECT_DIR)/../../src", "$(PROJECT_DIR)/../../../../include", "$(PROJECT_DIR)/../../../../external/raylib-5.5/src");',
    )
    text = text.replace('DEVELOPMENT_TEAM = A7A93GC9AY;\n', '')
    text = text.replace('CURRENT_PROJECT_VERSION = 1;', 'CURRENT_PROJECT_VERSION = 23;')
    text = text.replace('MARKETING_VERSION = 1.0;', 'MARKETING_VERSION = 0.2.3;')
    text = text.replace('PRODUCT_BUNDLE_IDENTIFIER = com.example.raylib;', 'PRODUCT_BUNDLE_IDENTIFIER = com.raycastcorp.eldoria;')
    text = text.replace('PRODUCT_NAME = "$(TARGET_NAME)";', 'PRODUCT_NAME = Eldoria;')
    text = text.replace('INFOPLIST_KEY_UIRequiredDeviceCapabilities = metal;', 'INFOPLIST_KEY_UIRequiredDeviceCapabilities = arm64;')
    text = text.replace(
        'INFOPLIST_KEY_UISupportedInterfaceOrientations = "UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight UIInterfaceOrientationPortrait";',
        'INFOPLIST_KEY_UISupportedInterfaceOrientations = "UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight";',
    )
    text = text.replace(
        'INFOPLIST_KEY_UIApplicationSupportsIndirectInputEvents = YES;',
        'INFOPLIST_KEY_UIApplicationSupportsIndirectInputEvents = YES;\n\t\t\t\tINFOPLIST_KEY_CFBundleDisplayName = Eldoria;\n\t\t\t\tINFOPLIST_KEY_NSLocalNetworkUsageDescription = "Eldoria usa a rede local somente quando você escolhe hospedar ou entrar em uma partida multiplayer.";',
    )
    macro_marker = "GCC_PREPROCESSOR_DEFINITIONS = (\n"
    macro_count = text.count(macro_marker)
    if macro_count == 0:
        raise SystemExit("Não foi possível localizar as definições de pré-processador do Xcode")
    text = text.replace(macro_marker, macro_marker + '\t\t\t\t\t"ELDORIA_IOS=1",\n')
    pbxproj.write_text(text)
    print(f"Projeto iOS preparado em {project_dir}")


if __name__ == "__main__":
    main()
