const installerArgumentIndex = process.argv.indexOf("--installer");
if (installerArgumentIndex === -1) {
  void import("./application.js");
} else {
  void import("./installer/index.js");
}
