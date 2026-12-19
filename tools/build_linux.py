"""Compatibility entry for Linux. Set VOVOTOOL_TC to override ~/work/toolchain-linux."""
from build import main


if __name__ == "__main__":
    main(linux=True)
