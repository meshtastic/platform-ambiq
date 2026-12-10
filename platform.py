# Copyright 2014-present PlatformIO <contact@platformio.org>
# Modified for platform-ambiq
# SPDX-License-Identifier: Apache-2.0

import sys

from platformio.public import PlatformBase


class AmbiqPlatform(PlatformBase):
    def is_embedded(self):
        return True

    def configure_default_packages(self, variables, targets):
        protocol = variables.get("upload_protocol", "")
        if not protocol and variables.get("board"):
            protocol = self.board_config(variables["board"]).get("upload.protocol", "")
        if protocol == "jlink" and "upload" in targets:
            self.packages["tool-jlink"]["optional"] = False
        return super().configure_default_packages(variables, targets)

    def get_boards(self, id_=None):
        result = super().get_boards(id_)
        for board in [result] if id_ else result.values():
            self._add_jlink_debug_tool(board)
        return result

    @staticmethod
    def _add_jlink_debug_tool(board):
        debug = board.manifest["debug"]
        debug["tools"] = {
            "jlink": {
                "server": {
                    "package": "tool-jlink",
                    "arguments": [
                        "-singlerun",
                        "-if", "SWD",
                        "-select", "USB",
                        "-device", debug["jlink_device"],
                        "-port", "2331",
                    ],
                    "executable": "JLinkGDBServerCL.exe" if sys.platform == "win32" else "JLinkGDBServer",
                },
                "default": True,
            }
        }
