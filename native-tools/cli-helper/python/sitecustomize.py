import builtins
import os
import sys

from MagicHat import mhcall, mhgetenv, mhsetenv, mhsettaskdetail, mhsettaskstate, mhsettasktitle


builtins.mhcall = mhcall
builtins.mhsetenv = mhsetenv
builtins.mhgetenv = mhgetenv
builtins.mhsettaskdetail = mhsettaskdetail
builtins.mhsettaskstate = mhsettaskstate
builtins.mhsettasktitle = mhsettasktitle

command_path = os.environ.get("MAGICHAT_CLI_COMMAND_PATH")
if sys.argv and sys.argv[0].endswith(".mh.py") and command_path and os.path.isabs(command_path):
	sys.path.insert(0, os.path.dirname(command_path))