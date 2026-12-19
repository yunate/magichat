import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const updateRepository = "ddmagichat/magichat-release";
const sourceRepository = "yunate/magichat";
const releaseTag = "latest";
const releaseTitlePrefix = "MagicHat Setup ";
const rootDirectory = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const appVersion = fs.readFileSync(path.join(rootDirectory, "VERSION"), "utf8").trim();
const versionPattern = /^\d+\.\d+\.\d+\.\d+$/;

if (!versionPattern.test(appVersion)) {
  throw new Error("VERSION must contain four numeric components, for example 1.0.0.0.");
}

const installerName = `MagicHat Setup ${appVersion}.exe`;
const installerPath = path.join(rootDirectory, "dist-release", installerName);
const publishedInstallerName = "MagicHat.Setup.exe";
const publishedInstallerPath = path.join(rootDirectory, "dist-release", publishedInstallerName);

for (const artifactPath of [installerPath]) {
  if (!fs.existsSync(artifactPath) || !fs.statSync(artifactPath).isFile()) {
    throw new Error(`Packaged artifact does not exist: ${artifactPath}`);
  }
}

function runGitHubCli(args, captureOutput = false) {
  const result = spawnSync("gh", args, {
    cwd: rootDirectory,
    encoding: captureOutput ? "utf8" : undefined,
    stdio: captureOutput ? ["ignore", "pipe", "inherit"] : "inherit",
    windowsHide: true,
  });

  if (result.error !== undefined) {
    throw new Error(`Unable to run GitHub CLI: ${result.error.message}`);
  }
  if (result.status !== 0) {
    throw new Error(`GitHub CLI exited with code ${result.status ?? "unknown"}.`);
  }
  return captureOutput ? result.stdout : undefined;
}

function compareVersions(left, right) {
  const leftParts = left.split(".").map(Number);
  const rightParts = right.split(".").map(Number);
  for (let index = 0; index < leftParts.length; index += 1) {
    if (leftParts[index] !== rightParts[index]) return leftParts[index] - rightParts[index];
  }
  return 0;
}

function getReleaseVersion(release) {
  if (typeof release.name !== "string" || !release.name.startsWith(releaseTitlePrefix)) {
    throw new Error(`Release ${releaseTag} must have a title starting with ${releaseTitlePrefix}.`);
  }
  const version = release.name.slice(releaseTitlePrefix.length);
  if (!versionPattern.test(version)) {
    throw new Error(`Release ${releaseTag} title must end with one four-component version.`);
  }
  return version;
}

function ensureRepositoryWriteAccess(repository) {
  const repositoryOutput = runGitHubCli(["api", `repos/${repository}`], true);
  const repositoryData = JSON.parse(repositoryOutput);
  if (repositoryData?.permissions?.push !== true) {
    const account = runGitHubCli(["api", "user", "--jq", ".login"], true)?.trim();
    throw new Error(`GitHub account ${account || "unknown"} does not have write access to ${repository}.`);
  }
}

function listRepositoryItems(repository, resource) {
  const output = runGitHubCli([
    "api",
    `repos/${repository}/${resource}?per_page=100`,
    "--paginate",
    "--slurp",
  ], true);
  const pages = JSON.parse(output);
  if (!Array.isArray(pages) || pages.some((page) => !Array.isArray(page))) {
    throw new Error(`GitHub ${resource} API returned an invalid response.`);
  }
  return pages.flat();
}

function deleteForeignAssets(repository, tag, assets) {
  for (const asset of assets) {
    if (asset.name === publishedInstallerName) continue;
    console.log(`Deleting stale asset ${asset.name} from release ${tag}.`);
    runGitHubCli(["release", "delete-asset", tag, asset.name, "--repo", repository, "--yes"]);
  }
}

function deleteOldReleasesAndTags(repository, releases) {
  for (const release of releases) {
    if (release.tag_name === releaseTag) continue;
    if (!Number.isSafeInteger(release.id) || release.id <= 0) {
      throw new Error("GitHub Releases API returned an invalid release ID.");
    }
    console.log(`Deleting old release ${release.tag_name}.`);
    runGitHubCli(["api", "--method", "DELETE", `repos/${repository}/releases/${release.id}`]);
  }
  const tags = listRepositoryItems(repository, "tags");
  for (const tag of tags) {
    if (typeof tag.name !== "string" || tag.name.length === 0) {
      throw new Error("GitHub Tags API returned an invalid tag name.");
    }
    if (tag.name === releaseTag) continue;
    console.log(`Deleting old tag ${tag.name}.`);
    runGitHubCli([
      "api",
      "--method",
      "DELETE",
      `repos/${repository}/git/refs/tags/${encodeURIComponent(tag.name)}`,
    ]);
  }
}

function createLatestRelease(repository, targetCommitish) {
  console.log(`Creating release ${releaseTag} for MagicHat ${appVersion} in ${repository}.`);
  fs.copyFileSync(installerPath, publishedInstallerPath);
  runGitHubCli([
    "release",
    "create",
    releaseTag,
    publishedInstallerPath,
    "--repo",
    repository,
    "--target",
    targetCommitish,
    "--title",
    `${releaseTitlePrefix}${appVersion}`,
    "--notes",
    `MagicHat ${appVersion}`,
    "--latest",
  ]);
}

function publishRelease(repository) {
  const releases = listRepositoryItems(repository, "releases");
  const latestRelease = releases.find((release) => release.tag_name === releaseTag);
  if (latestRelease === undefined) {
    createLatestRelease(repository, "main");
  } else {
    if (!Array.isArray(latestRelease.assets)) {
      throw new Error(`Release ${repository}/${releaseTag} metadata is invalid.`);
    }

    const previousVersion = getReleaseVersion(latestRelease);
    if (compareVersions(appVersion, previousVersion) < 0) {
      throw new Error(`VERSION ${appVersion} is older than published version ${previousVersion} in ${repository}.`);
    }

    console.log(`Publishing ${publishedInstallerName} for MagicHat ${appVersion} to ${repository} release ${releaseTag}.`);
    fs.copyFileSync(installerPath, publishedInstallerPath);
    runGitHubCli([
      "release",
      "upload",
      releaseTag,
      publishedInstallerPath,
      "--repo",
      repository,
      "--clobber",
    ]);
    runGitHubCli([
      "release",
      "edit",
      releaseTag,
      "--repo",
      repository,
      "--title",
      `${releaseTitlePrefix}${appVersion}`,
      "--notes",
      `MagicHat ${appVersion}`,
      "--latest",
    ]);
    deleteForeignAssets(repository, releaseTag, latestRelease.assets);
  }
  if (repository === updateRepository) {
    deleteOldReleasesAndTags(repository, releases);
  }
  console.log(`Published ${publishedInstallerName} for MagicHat ${appVersion} to ${repository}.`);
}

const [target] = process.argv.slice(2);
if (process.argv.length > 3 || (target !== undefined && target !== "update" && target !== "source")) {
  throw new Error("Expected a single release target: update or source.");
}
const repositories = target === undefined
  ? [updateRepository, sourceRepository]
  : [target === "update" ? updateRepository : sourceRepository];

runGitHubCli(["auth", "status"]);
const isSourceWorkflow = target === "source"
  && process.env.GITHUB_ACTIONS === "true"
  && process.env.GITHUB_REPOSITORY === sourceRepository;
if (!isSourceWorkflow) {
  for (const repository of repositories) {
    ensureRepositoryWriteAccess(repository);
  }
}
for (const repository of repositories) {
  publishRelease(repository);
}