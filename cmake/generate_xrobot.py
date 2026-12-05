"""Generate XRobot inputs using the dependency sources tracked by MC02."""

import argparse
from importlib.metadata import version
from pathlib import Path

from xrobot.generate_main import generate, validate_all
from xrobot.lock import _load_lock, write_cmake
from xrobot.module_parser import module_record
from xrobot.project import Project
from xrobot.source_manager import load_yaml


def main():
    """构建时补齐生成文件，或按指定的车型重新生成 XRobot 入口。"""
    parser = argparse.ArgumentParser(description=__doc__)
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--prepare", action="store_true", help="Create missing build inputs")
    action.add_argument("--check", action="store_true", help="Validate all vehicle configurations")
    action.add_argument("-c", "--config", type=Path, help="Select a vehicle configuration")
    args = parser.parse_args()

    project = Project(Path(__file__).resolve().parents[1])
    pin = str(load_yaml(project.modules_dir / "modules.yaml")["xrobot"])
    if version("xrobot") != pin:
        parser.error(f"This project requires xrobot=={pin}")
    records = _load_lock(project.lock)["modules"]
    modules = {}
    for identity in sorted(records):
        directory = project.modules_dir / identity
        if not directory.is_dir():
            parser.error(f"Missing module source: {directory}")
        modules[identity] = module_record(identity, directory)

    if args.check:
        print(f"Validated {validate_all(project, modules)} XRobot configurations")
        return

    write_cmake(project.modules_dir, records)
    if args.prepare and project.header.is_file():
        return

    config = args.config.resolve() if args.config else project.selected_config()
    if config not in project.configs():
        parser.error(f"Configuration must be one of the YAML files under User/: {config}")
    generate(project, config, modules=modules)
    print(f"Generated User/xrobot_main.hpp for {project.relative(config)}")


if __name__ == "__main__":
    main()
