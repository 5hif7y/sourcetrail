# Sourcetrail plugin: Java

The Java language plugin of [Sourcetrail](https://github.com/5hif7y/sourcetrail).
Sourcetrail checks it out as the submodule `plugins/java`.

## Contents

| Path | What |
|---|---|
| `settings/` | `sourcetrail_plugin_java`: the settings of the Java source groups (empty projects, Maven, Gradle), the detectors of the Java runtime, the JRE system libraries and Maven, and the manifest `java-settings` (`makeJavaSettingsPluginManifest`). It registers the settings factories and the path prefillers with the core through reversible effects. |
| `lib/` | `Sourcetrail_lib_java`: the JNI bridge to the indexer and its source group factory module, the plugin `java` (`sourcetrail_java_plugin`, loaded from `app/plugins`). |
| `java_indexer/` | The indexer itself, `java-indexer.jar`, built with Maven into `<app>/data/java/lib`. |
| `data/` | Deployed to `<app>/data/java`: the Gradle init script. |

## Building

The plugin builds inside a Sourcetrail checkout; Sourcetrail's `CMakeLists.txt`
adds it with `add_subdirectory(plugins/java)`. With `BUILD_JAVA_LANGUAGE_PACKAGE`
it needs a JDK 21 or newer (JNI) and Maven for the jar. Without it only the
settings classes are built, and Java source groups cannot be indexed.

With the shared core (the desktop build), `sourcetrail_plugin_java` is a shared
library next to it (`sourcetrail_java_settings`).

## Tests and CI

The Sourcetrail repository's CI builds the plugin and runs its unit tests (the
Java parser, Maven and Gradle suites of `Sourcetrail_test`) with the core it
belongs to.

## License

GPL-3.0, like Sourcetrail.
