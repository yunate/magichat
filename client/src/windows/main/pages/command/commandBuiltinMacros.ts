import { dirname } from "pathe";
import { TreeViewPath } from "../../../../../../common/treeView";
import type { TextEditAdditionalParamScope, TextEditParam } from "../../../../components/textEdit";

export function createCommandBuiltinScope(
  workspacePath: string,
  commandPath: string | null,
): TextEditAdditionalParamScope {
  const root = TreeViewPath.normalize(workspacePath, "Command workspace path");
  const separator = /^[a-zA-Z]:\//.test(root) ? "\\" : "/";
  const params: TextEditParam[] = [
    { key: "__root__", value: root.replaceAll("/", separator), enabled: true },
  ];
  if (commandPath !== null) {
    const current = TreeViewPath.normalize(commandPath, "Command item path");
    params.push(
      { key: "__current__", value: current.replaceAll("/", separator), enabled: true },
      { key: "__current_folder__", value: dirname(current).replaceAll("/", separator), enabled: true },
    );
  }
  return { label: "Built-in", sourcePath: root, params };
}
