# Quick Run provider contract

Google and ChatGPT are optional Quick Run actions, both off by default. Enable them in Settings → Plugins. Type `g <query>` or `gpt <prompt>` and explicitly select the row or press Enter. No website opens during typing, selection changes or preview rendering. The provider model is Blood; the native adapter only executes validated argv and, for ChatGPT, copies the prompt before opening the website.

- The bounded registry is resolved against the current raw query and configuration. Passing an empty manifest loads the built-in definitions, which still require explicit opt-in.
- Call `runner_provider_query(registry, raw_text)` before folding or
  transliterating app search. If it returns None, continue the existing
  app/command search. Literal prefixes are lowercase and require a space for
  browser providers. A result has a stable provider `id`, a display `label`
  and planned `argv`, plus an optional explicit clipboard payload. Do not launch or write clipboard on query, list construction or focus.
- On actual click/Enter activation of the visible selected row, call
  `runner_provider_select(registry, current_raw_text, row.id, true)`.
  Invalidate the selected row when text or registry changes; resolve again
  against current state. On Escape, focus loss or navigation never activate.
- Dispatch returned argv using the existing native asynchronous process API,
  e.g. `g_spawn_async` with `G_SPAWN_SEARCH_PATH`. Do not join arguments or
  pass them through a shell/command parser. `runner_provider_pack_argv`
  optionally provides bounded NUL-delimited arguments for a length-aware
  FFI transport (empty result means invalid). Native side must validate the
  span, final NUL and argument count, then build argv with NULL terminator.
  Only use this transport after explicit selection. The clipboard adapter uses a private memfd, no prompt in process arguments, and a two-second bounded wait; if copying fails, no browser opens.
- Google opens an HTTPS search URL with the explicitly selected query
  encoded as UTF-8. ChatGPT uses the normal website URL and an explicit
  "Copy prompt and open ChatGPT" action: after activation, the adapter
  copies the prompt locally through wl-clipboard and opens the site. The
  user pastes the prompt themselves; no undocumented query parameter, API
  integration, credential discovery, background request or local query log.
  Google queries may enter browser history; ChatGPT prompts enter the
  clipboard only after this labeled action is selected.

## Local registry format

The shell reads a user-edited local UTF-8 `$XDG_CONFIG_HOME/sangui/runner-providers.tsv` manifest and passes its content to the registry. Provider IDs can be disabled independently with booleans in `[runner-providers]`; the two built-in providers also have graphical toggles. All provider IDs default to false unless explicitly enabled. This format never fetches external manifests or runs
plugin installers. No script is executed at load time. Use one tab-separated
record per line. Blank/invalid lines are ignored, duplicate IDs and prefixes
keep the earlier valid definition, and limits are 16 KiB manifest, 32 total
providers, 32-byte lowercase ASCII IDs/prefixes and 128-byte labels.

```text
docs	docs	Search Docs in browser	url	https://example.org/search?q=
files	:files	Open file manager	exec	/usr/bin/nautilus	/home/user/My Files
```

A browser provider requires an HTTPS URL with an ASCII hostname, a slash
after the hostname and a final `?q=` or `&q=`. Incoming query bytes are
percent-encoded, not interpolated into argv or the network host. A local
action requires the literal trigger `:id` and an explicitly configured
absolute executable in /usr/bin or /bin plus zero or more fixed argv fields.
It accepts no query arguments, shell substitutions, pipes, aliases or glob
expansion; common shells and privilege launchers are rejected. Local actions
run with the user's own privileges, so only register commands the user trusts
(including their configured arguments). This is not a process sandbox.

Blood tests use a pure mock argv adapter; `tests/runner_providers.py` additionally runs the actual native activation path with temporary fake `xdg-open` and `wl-copy` executables. No website or real clipboard is used.
