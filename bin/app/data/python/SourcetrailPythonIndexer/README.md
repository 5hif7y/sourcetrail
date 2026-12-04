# SourcetrailPythonIndexer
Python Indexer for Sourcetrail based on [jedi](https://github.com/davidhalter/jedi), [parso](https://github.com/davidhalter/parso) and [numbat](https://github.com/quarkslab/numbat), which writes the Sourcetrail database.

This is the copy that ships with the [5hif7y/sourcetrail](https://github.com/5hif7y/sourcetrail) fork. It started from [CoatiSoftware/SourcetrailPythonIndexer](https://github.com/CoatiSoftware/SourcetrailPythonIndexer) and was changed for the fork: `sourcetraildb.py` is a shim over numbat instead of the SourcetrailDB bindings, and `run.py` keeps a daemon per database and interpreter so that jedi's caches stay warm between files. The build copies it to `app/data/python/SourcetrailPythonIndexer`, where the Python source group finds it.

## Description
The SourcetrailPythonIndexer brings Python support to Sourcetrail: definitions, calls, field and type usages, inheritance, imports and local variables.

!["find field references"](images/readme/field_references.png "find field references")


## Requirements
* [Python 3](https://www.python.org)
* The packages pinned in `requirements.txt`: jedi 0.20.0, parso 0.8.7 and numbat 0.1.0

numbat 0.2.x writes a column that the Sourcetrail database does not have, so the indexer refuses it with an error that gives the command below.


## Setup
Install the pinned packages into the `python` that Sourcetrail will find on the `PATH`:

```
python -m pip install -r requirements.txt
```


## Running the Source Code
To index an arbitrary Python source file, execute the command:

```
$ python run.py index --source-file-path=path/to/your/python/file.py --database-file-path=path/to/output/database/file.srctrldb
```

This will index the source file and store the data to the provided database filepath. If the database does not exist, an empty database will be created.

You can access an overview that lists all available commands by providing the `-h` argument, which will print the following output to your console:
```
$ python run.py -h
usage: run.py [-h] [--version] {index,check-environment} ...

Python source code indexer that generates a Sourcetrail compatible database.

optional arguments:
  -h, --help            show this help message and exit
  --version             show program's version number and exit

commands:
  {index,check-environment}
    index               Index a Python source file and store the indexed data
                        to a Sourcetrail database file. Run "index -h" for
                        more info on available arguments.
    check-environment   Check if the provided path specifies a valid Python
                        environment. This command exits with code "0" if a
                        valid Python environment has been provided, otherwise
                        code "1" is returned. Run "check-environment -h" for
                        more info on available arguments.
```

You can also view a detailed summary of all available arguments for the `index` command by providing the `-h` argument here. This will print the following output to your console:
```
$ python run.py index -h
usage: run.py index [-h] --source-file-path SOURCE_FILE_PATH
                    --database-file-path DATABASE_FILE_PATH
                    [--environment-path ENVIRONMENT_PATH] [--clear]
                    [--verbose] [--shallow]

optional arguments:
  -h, --help            show this help message and exit
  --source-file-path SOURCE_FILE_PATH
                        path to the source file to index
  --database-file-path DATABASE_FILE_PATH
                        path to the generated Sourcetrail database file
  --environment-path ENVIRONMENT_PATH
                        path to the Python executable or the directory that
                        contains the Python environment that should be used to
                        resolve dependencies within the indexed source code
                        (if not specified the path to the currently used
                        interpreter is used)
  --clear               clear the database before indexing
  --verbose             enable verbose console output
  --shallow             use a quick indexing mode that matches references by
                        name and ignores most of the context
```


## Sourcetrail Integration
Sourcetrail has a built-in "Python Source Group": add one to a project, list the files or folders to index and start indexing. The command-line tool indexes the same project with `sourcetrail_cli project.srctrlprj`. Each file runs `python -X utf8 run.py index …`; set the `SourcetrailPythonIndexer` environment variable to use a copy of the indexer in another directory.

Bugs and changes go to the [fork's issue tracker](https://github.com/5hif7y/sourcetrail/issues).



## Features

!["view class members"](images/readme/class_members.png "view class members")

View a class' internal structure to find out which member functions and variables are available and where they are defined.

<br />

!["find field references"](images/readme/field_references.png "find field references")

Find out where a member variable is actually coming from and where it is accessed.

<br />

!["inspect function calls"](images/readme/function_calls.png "inspect function calls")

Inspect call sites of functions all accross the code base.

<br />

!["view local variable usages"](images/readme/local_symbols.png "view local variable usages")

View the definitions of local variables and their usages (note that the definition of `bar` in the `else` branch is not highlighted).
