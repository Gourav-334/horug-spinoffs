# Session 5: Intent recognition

This router recognizes a controlled set of commands and returns JSON. It
never executes system commands. HORUG recognizes canonical command shapes in
`intents.horg`; C reuses Session 2's tokenizer and normalization, maps
synonyms, extracts parameters, applies ambiguity policies, and formats the
result. The same canonical sequence is checked by a conventional C pattern
matcher as a reference.

## Build and run

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/intent_router --evaluate
./build/intent_router --text "could you start the service"
```

Each result contains `intent`, `parameters`, `matched_rule`, `accepted`, a
reason, an explanation trace, and the C reference comparison. No confidence
score is reported.

## Policies

- **Synonyms:** `open`/`launch`; `show`/`get`/`check` status; `search`/`find`/
  `lookup`/`look up`; and `help`, `get help`, or `what can you do`.
- **Optional wording:** leading `please`, `kindly`, `could you`, `can you`,
  and `would you` are stripped. `the`, `me`, `current`, and `now` are accepted
  only in the documented command positions.
- **Word order:** verbs precede their target. Unsupported order or extra words
  reject the command.
- **Ambiguity:** `start browser` is ambiguous because `start` is reserved for
  services; use `open` or `launch` for an application. `open service` is not a
  supported application.
- **Conflicts:** two command verbs joined by `and` produce `UNKNOWN`. Search
  consumes the remaining words as query text.
- **Parameters:** supported applications are `browser`, `calculator`,
  `editor`, and `settings`; supported services are `database`, `web`, and
  `cache`, plus the default `service`. Search requires a nonempty query.
- **Unsupported requests:** malformed inputs, missing parameters, unknown
  targets, and out-of-scope requests produce `UNKNOWN` with a reason.

The `.horg` grammar receives canonical symbols such as
`RESTART_SERVICE SERVICE_PARAMETER`; it does not interpret arbitrary natural
language. Adding an intent requires its canonical transition path, a C
synonym/parameter mapping, the C reference pattern, and labeled tests. The
core HORUG replay and result-formatting flow remains unchanged.

## Labeled evaluation

The 31-example dataset includes supported commands and paraphrases, all seven
supported intent classes, ambiguous phrases, conflicting commands, malformed
inputs, unexpected parameters, and out-of-scope requests. `--evaluate`
reports accuracy, macro precision/recall/F1, unknown recall, false acceptance
rate among unknown examples, and average end-to-end recognition latency for
the current build and machine. These figures describe only this small corpus;
they are not calibrated probabilities or a broad language-understanding
claim.
