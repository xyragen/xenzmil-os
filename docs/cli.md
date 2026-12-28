# Xenz command line

The first Xenz executable command is package search:

```sh
xenz pkg --search <query>
```

By default it reads the optional local ISO index at the configured
`[repos].local_iso_pkgs/index.yml`, then the synced index at
`/var/db/xenz/index/index.yml`. Each matching package is printed as
`category/name`, version, and description separated by tabs. Search is an
ASCII case-insensitive substring match across category, package name, version,
and description. A query with no matches prints `No packages found.`.

For development and alternate repositories, one or more explicit indexes can
be supplied:

```sh
xenz pkg --search nvidia --index-file ./index.yml
```

Missing or invalid indexes return status 1. Invalid command syntax returns
status 2. This binary currently implements package search; the remaining
commands are added as their complete behaviors are implemented.
