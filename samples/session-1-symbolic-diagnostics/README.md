# Session 1: Symbolic AI and rule-based reasoning

This is a small, explainable device-diagnostics expert system. It uses HORUG
to validate and control a finite sequence of diagnostic stages. C implements
fact storage, predicate semantics, rule matching, conclusion derivation, and
the explanation trace. HORUG does not perform the symbolic inference.

## Build and run

From this directory:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/symbolic_diagnostics --case configuration-failure --check-determinism
```

Cases: `configuration-failure`, `missing`, `contradictory`, `no-power`,
`healthy`, `local-failure`, and `upstream`.

## Semantics and conflict resolution

Each predicate stores positive and negative evidence independently. Positive
only means true, negative only means false, neither means unknown, and both
means contradictory. The application stops rule evaluation on contradiction
and reports incomplete reasoning when a required predicate is unknown.

The C rule engine scans rules in the documented priority order R1 through R6.
It fires the first applicable new derivation and rescans from R1. A derived
fact is inserted only once, which prevents duplicate firing and makes progress
monotonic. Evaluation stops when a conclusion is reached, when no rule can
fire, or after eight rounds. The bound protects the sample from accidental
cycles if rules are extended.

HORUG's `diagnostics.horg` definition contains the permitted order and
branches for power, network, interface, and gateway observations. C turns the
predicate values into symbols and passes them to `horug_str_test`. The
conventional C comparator follows the same branches with handwritten control
flow, then both paths use the same C inference rules.

## Comparison notes

The executable reports average controller time for 5,000 runs on the current
machine. This measures only HORUG versus handwritten C path control; it is not
a benchmark of the C inference engine or a general performance claim. Timing
varies by machine and build. The `.horg` definition is the finite control
specification; the rules, predicates, and conclusion logic remain C code.

For maintainability, adding a diagnostic stage requires editing the `.horg`
path and the C symbol/predicate mapping. Adding an inference rule requires
updating the ordered C rule logic and its explanation. The sample makes this
boundary visible rather than claiming that HORUG alone runs arbitrary rules.
