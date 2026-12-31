# DataVault

A tiny in-memory database engine for the command line, written in C++17.

**Status:** Week 2 of 4 — filtering, updating, deleting, and saving to disk.

## Build & Run

```bash
g++ -std=c++17 -Wall -Wextra -o datavault main.cpp
./datavault              # uses datavault.db in the current folder
./datavault mydata.db    # or choose your own save file
```

On Windows PowerShell run `.\datavault.exe` instead.

## How it works

- A **record** is a `std::map<std::string, std::string>` (field name → value).
- A **table** is a `std::vector<Record>`.
- Records can have any number of fields, and different records can have different fields. Missing values show as `-`.
- Each input line is tokenized, then **parsed** into conditions / field lists, then **executed**. Parsing and execution are separate functions.
- On startup the table is loaded from the save file (if it exists). On `QUIT` (or Ctrl+D) it is saved automatically.

## Command reference

Commands and keywords (`WHERE`, `SET`, `AND`) are case-insensitive. Field names and values are case-sensitive. Use double quotes around values containing spaces, e.g. `name="Asha Rao"`.

| Command | Description |
|---|---|
| `INSERT key=value [key=value ...]` | Add a record. |
| `SELECT ALL` | Show every record as an aligned table. |
| `SELECT WHERE f=v [AND f=v ...]` | Show only records where **all** conditions match. |
| `UPDATE WHERE f=v [AND ...] SET f=v [f=v ...]` | Set fields on every matching record. `SET` can add a new field. |
| `DELETE WHERE f=v [AND f=v ...]` | Remove every matching record. |
| `HELP` | List all commands. |
| `QUIT` | Save to disk and exit (`EXIT` also works). |

### Examples

```
datavault> INSERT name=Asha age=21 city=Hyderabad
OK: inserted 1 record (1 total).
datavault> INSERT name=Meera age=21 city=Pune
OK: inserted 1 record (2 total).
datavault> SELECT WHERE age=21 AND city=Pune
+-------+-----+------+
| name  | age | city |
+-------+-----+------+
| Meera | 21  | Pune |
+-------+-----+------+
1 record(s)
datavault> UPDATE WHERE name=Meera SET age=22 team=A
OK: updated 1 record(s).
datavault> DELETE WHERE city=Hyderabad
OK: deleted 1 record(s) (1 remaining).
datavault> QUIT
Saved 1 record(s) to datavault.db
Bye!
```

A condition matches a record only if the record has that field **and** its value is exactly equal. `SELECT WHERE`, `UPDATE`, and `DELETE` with no matches print `(no matching records)` or `0 record(s)` rather than an error.

## Error handling

Malformed commands print an error (and a usage line) and the program keeps running. Nothing is changed if any part of a command is invalid.

| Input | Problem reported |
|---|---|
| `INSERT name` | missing `=` |
| `SELECT WHERE` | expected a condition |
| `SELECT WHERE a=1 b=2` | conditions must be joined with `AND` |
| `SELECT WHERE a=1 AND` | `AND` must be followed by a condition |
| `UPDATE WHERE a=1` | needs a `SET` clause |
| `UPDATE WHERE a=1 SET` | `SET` needs at least one `field=value` |
| `DELETE` | must start with `WHERE` (no accidental delete-everything) |

## On-disk file format

A plain text file, one line per item:

```
#DATAVAULT 1
#COLUMNS name;age;city;team
name=Asha;age=21;city=Hyderabad
name=Ravi;age=26;city=Pune;team=A
name=Asha Rao;age=30
```

- Line 1 is a version header. Other lines starting with `#` are metadata.
- `#COLUMNS` stores the column order used by `SELECT ALL`.
- Every other line is **one record**: `key=value` pairs separated by `;`.
- Special characters inside keys or values are escaped with a backslash: `\\` for a backslash, `\;` for a semicolon, `\=` for an equals sign, `\n` for a newline.
- Blank lines are ignored. A malformed line prints a warning with its line number and is skipped; the rest of the file still loads.
- If the save file does not exist, the program starts with an empty table.
- On startup the program prints how many records it loaded, so parsing bugs are easy to spot.

## Testing Week 1 commands (regression)

```bash
bash run_tests.sh
```

This compiles the program and checks the Week 1 commands (`INSERT`, `SELECT ALL`, `HELP`, errors, `QUIT`) plus the Week 2 commands and save/restart behavior. It prints PASS or FAIL for each check.

## Roadmap

- **Week 3:** hash index and timing comparison
- **Week 4:** multiple tables, automated tests, final demo
