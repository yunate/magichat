import fs from "node:fs";
import { createRequire } from "node:module";
import path from "node:path";

const require = createRequire(import.meta.url);

export function createInstallerScript() {
  const templateDirectory = path.join(path.dirname(require.resolve("app-builder-lib/package.json")), "templates", "nsis");
  const installSection = [
    `!include "${path.join(templateDirectory, "include", "installer.nsh")}"`,
    "!insertmacro installMagicHat",
    "",
  ].join("\n");
  const multiUserInclude = `!include "${path.join(templateDirectory, "multiUser.nsh")}"\n`;
  const assistedInstallerTemplate = fs.readFileSync(path.join(templateDirectory, "assistedInstaller.nsh"), "utf8");
  const directoryPage = "    !insertmacro skipPageIfUpdated\n    !insertmacro MUI_PAGE_DIRECTORY";
  const installFilesPre = "    Function instFilesPre\n";
  const installFilesPage = "  !insertmacro MUI_PAGE_INSTFILES";
  if (!assistedInstallerTemplate.includes(directoryPage)
    || !assistedInstallerTemplate.includes(installFilesPre)
    || !assistedInstallerTemplate.includes(installFilesPage)) {
    throw new Error("Unsupported electron-builder directory page template.");
  }
  const assistedInstallerInclude = assistedInstallerTemplate
    .replace(directoryPage, [
      "    !define MUI_PAGE_CUSTOMFUNCTION_PRE magicHatDirectoryPre",
      "    !insertmacro MUI_PAGE_DIRECTORY",
      "",
      "    Function magicHatDirectoryPre",
      "      ${If} $perMachineInstallationFolder != \"\"",
      "      ${OrIf} ${isUpdated}",
      "        Abort",
      "      ${EndIf}",
      "    FunctionEnd",
    ].join("\n"))
    .replace(installFilesPre, [
      installFilesPre.trimEnd(),
      "      ${If} $perMachineInstallationFolder != \"\"",
      "        StrCpy $INSTDIR $perMachineInstallationFolder",
      "        Return",
      "      ${EndIf}",
      "",
    ].join("\n"))
    .replace(installFilesPage, [
      "  !define MUI_PAGE_CUSTOMFUNCTION_LEAVE magicHatInstallPageLeave",
      "  !define MUI_INSTFILESPAGE_ABORTHEADER_TEXT \"$magicHatFailureTitle\"",
      "  !define MUI_INSTFILESPAGE_ABORTHEADER_SUBTEXT \"$magicHatFailureSubtitle\"",
      installFilesPage,
    ].join("\n"));
  return { templateDirectory, installSection, multiUserInclude, assistedInstallerInclude };
}