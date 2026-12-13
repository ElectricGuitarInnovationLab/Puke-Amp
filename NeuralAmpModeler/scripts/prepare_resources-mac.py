#!/usr/bin/env python3

# this script will copy the project's resources (pngs, ttfs, svgs etc) to the correct place
# depending on the value of PLUG_SHARED_RESOURCES in config.h
# resources can either be copied into the plug-in bundle or into a shared path
# since the shared path should be accesible from the mac app sandbox,
# the path used is ~/Music/SHARED_RESOURCES_SUBPATH

import os, sys, shutil

scriptpath = os.path.dirname(os.path.realpath(__file__))
projectpath = os.path.abspath(os.path.join(scriptpath, os.pardir))

IPLUG2_ROOT = "../../iPlug2"

sys.path.insert(0, os.path.join(os.getcwd(), IPLUG2_ROOT + "/Scripts"))

from parse_config import parse_config


def main():
    config = parse_config(projectpath)

    print("Copying resources ...")

    if config["PLUG_SHARED_RESOURCES"]:
        dst = (
            os.path.expanduser("~")
            + "/Music/"
            + config["SHARED_RESOURCES_SUBPATH"]
            + "/Resources"
        )
    else:
        dst = os.path.join(
            os.environ["TARGET_BUILD_DIR"],
            os.environ["UNLOCALIZED_RESOURCES_FOLDER_PATH"]
        )

    if os.path.exists(dst) == False:
        os.makedirs(dst + "/", 0o0755)

    if os.path.exists(projectpath + "/resources/img/"):
        imgs = os.listdir(projectpath + "/resources/img/")
        for img in imgs:
            print("copying " + img + " to " + dst)
            shutil.copy(projectpath + "/resources/img/" + img, dst)

    if os.path.exists(projectpath + "/resources/fonts/"):
        fonts = os.listdir(projectpath + "/resources/fonts/")
        for font in fonts:
            print("copying " + font + " to " + dst)
            shutil.copy(projectpath + "/resources/fonts/" + font, dst)

    third_party_notices = projectpath + "/installer/ThirdPartyNotices.txt"
    if os.path.exists(third_party_notices):
        print("copying ThirdPartyNotices.txt to " + dst)
        shutil.copy(third_party_notices, dst)

    models_src = os.path.abspath(os.path.join(projectpath, os.pardir, "Models"))
    models_dst = os.path.join(dst, "Models")
    if os.path.exists(models_src):
        print("copying Models to " + models_dst)
        shutil.copytree(models_src, models_dst, dirs_exist_ok=True,
                        ignore=shutil.ignore_patterns(".DS_Store"))
        # Drop old capture names from incremental bundles.
        for category in ("Amp", "FX"):
            category_src = os.path.join(models_src, category)
            category_dst = os.path.join(models_dst, category)
            if os.path.isdir(category_src):
                for name in os.listdir(category_dst):
                    if name.endswith(".nam") and not os.path.exists(os.path.join(category_src, name)):
                        os.remove(os.path.join(category_dst, name))
        # Remove Finder metadata left in incremental builds before signing.
        for folder, _, files in os.walk(models_dst):
            if ".DS_Store" in files:
                os.remove(os.path.join(folder, ".DS_Store"))


if __name__ == "__main__":
    main()
