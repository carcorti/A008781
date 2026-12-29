# A008781 · The spectrum of cubic adjacent sums on a circle

Carlo Corti · [Paper (PDF)](paper/A008781.pdf) · [TeX source](paper/A008781.tex) · [Counts](data/b008781.txt) · [Lower-search diagnostics](data/a008781.txt)

Arrange the labels 0 through n-1 once each around a circle. Cube the sum of each adjacent pair, including the closing pair, and add. **a(n) counts distinct totals**, regardless of multiplicity. For n=1 the sum is zero. For n=2 both edges use the same pair.

The [OEIS entry](https://oeis.org/A008781) consulted on 28 December 2026 ended at a(15)=7313. The computation reproduces those 15 counts and gives 113 further consecutive terms, from a(16)=9604 to **a(128)=44344925**. The paper credits the historical contributors. No claim is made for n=129.

## Check the data

Run from the root of a clean copy on 64-bit Linux with GCC, GNU Make, Python 3.10 or later and an executable temporary directory. Tested with GCC 13.3.0 and CPython 3.12.3. Python uses only its standard library. The C program reads its own executable through Linux procfs. The following commands need neither TeX nor Lean.

```sh
python3 -IB verify.py
```

This checks the file inventory and SHA-256 manifest, builds the serial C17 program in temporary storage with the supplied Makefile, runs its bounded self-test, and checks both manuscript tables, the 128 original records, telemetry and both data files. The expected last line is **A008781 verification PASS**. A nonzero exit indicates failure. Start from a fresh copy if a file is missing, altered or unexpected. The validator ignores only the root Git metadata directory. The tracked `.gitignore` keeps common local build products out of Git. Keep build products outside the source tree.

For the additional mathematical checks and a fresh computation through 18, run

```sh
python3 -IB verify.py --extended --reproduce 18
```

- `check/oracle.py` compares original cyclic cube sums through 10 and unrestricted subset results through 18, including complete reconstructed supports at 16, 17 and 18.
- `check/campaign.py` checks the two finite upper certificates, including the fixed edge 10–11 at n=12. It uses `check/paths.py` to compare each lower bit and the next eight positions at 16, 17, 26, 41 and 71.
- `check/middle.py` replays the restricted families in reverse order at 16, 17, 26, 41, 64, 101 and 128 using the recorded pass counts. It checks coverage and inclusion of the lower witnesses.
- `check/tables.py` checks table entries, constructions, insertion gains and quadratic comparisons. It runs in the default check too.

The Python mathematical routines come from the original validation. Their packaging removes machine-specific drivers. The portable receipt audit and `verify.py` replace the original host and binary checks. C and Python share development history, and individual tests share normalization, cut identities or order families. The 71 check takes the width as input. Above 18 the full counts rely on the three-interval argument and computation.

## Recompute all terms

```sh
python3 -IB verify.py --reproduce 128
```

This separate, more expensive command calls the rebuilt `src/a008781` in `probe N` mode for each size. It compares all scientific fields, including every lower bit, against the saved records. It leaves the original data untouched. To inspect one result without the driver, use a temporary build.

```sh
d=$(mktemp -d)
cp -R src "$d/"
make -C "$d/src"
"$d/src/a008781" probe 16
```

The original serial run used `src/a008781 run 128` with a private receipt directory, GCC 13.3.0 at -O3 and an AMD Ryzen 9 7940HS under Linux. It took about 249 seconds and peaked at 456084 KiB RSS. Allow several minutes and a few GiB of free memory for reproduction and the extended checks. Machine, compiler, per-size startup and memory costs vary. The default check is much smaller. An allocation failure, timeout or failed coverage check gives no result for the affected size.

## How to read the records

Set `m=n-1` and `T=nm/2`. Each edge contributes `xy(x+y)/2` to U. The original total equals `2T^2+6U`, so counting U gives exactly the desired count. The proofs are in sections 2–4 of the paper. These supersede the historical strategy note mentioned in the C header. No auxiliary strategy file is required.

- `data/b008781.txt` contains decimal pairs `n a(n)` for 1 through 128.
- `data/a008781.txt` extends the diagnostic table to all 113 sizes from 16 through 128. Its columns are `n L H passes W Z last`. L and H bound U sharply. Passes include repetitions and the final refinement. W is the length of the exhaustive lower mask. Z counts absent offsets there and last gives the largest absent offset.
- `runs/receipts.gz` is one gzip stream of 10328 bytes. Its 313736 uncompressed bytes are the 128 original LF-terminated records in order, one per line from 001.dat through 128.dat. The driver extracts them automatically. To inspect them directly use `gzip -dc runs/receipts.gz`. Split each line on single spaces into `A008781 executable_id n L H count W passes mask checksum`. The mask is empty through 15. A one at zero-based offset j means L+j occurs. The two hexadecimal fields are FNV-1a-64 values for the executed binary and the line body. A new build may have a different identity.
- `runs/run.log` records timing, counters, ordered counts and the SHA-256 digest of the ordered receipt hash list. The initial digest identifies the historical operator inputs. The original executable SHA-256 was `e48f28f4cfdc15287d1d34032041a35fb1f53ac1bb152658cedc68291aae558d`. Neither the old binary nor its host environment is needed.
- `runs/count.tsv` contains n, width, peak keys, attempts and instrumented heap bytes. The first four fields are compared with the run. The last measures the sizing variant only.

For n from 16 through 128 the restricted orders witness every integer from L+W through H-1999 inclusive. A failed restricted search cannot establish absence. The exhaustive lower search determines Z. Exactly five upper deficits are absent, giving `a(n)=H-L+1-Z-5`. For example, at 128 there are 1947 lower gaps in 5782 positions. The saved masks support exact reassembly. Establishing completeness also requires the proof and producer.

### Optional work-count experiment

The following full-range diagnostics reuse the C middle routine and the frontier loop. They reproduce the sizing comparison, not a second enumeration. The minimum-charge variant cannot recover the set of attainable weights. Run in Bash from the repository root.

```bash
(
  set -e
  d=$(mktemp -d)
  cp -R src check runs "$d/"
  cd "$d"
  gcc -std=c17 -O3 check/coverage.c -o coverage
  ./coverage 2>coverage.log
  python3 -IB check/sizing.py size.c
  gcc -std=c17 -O3 size.c -o size
  ./size >observed.tsv
  diff -u <(awk '{print $1,$2,$3,$4}' runs/count.tsv) <(awk '{print $1,$2,$3,$4}' observed.tsv)
)
```

## Paper and formal checks

The single TeX source contains its bibliography and tables. Use pdfLaTeX with the LaTeX base, recommended and extra packages and T1 fonts (tested with TeX Live 2023). No external figures or BibTeX run are needed. Rebuild the [paper](paper/A008781.pdf) in a temporary directory with the commands below. The distributed PDF is checksummed. Build dates and toolchain differences can change the bytes of a rebuilt copy.

```sh
d=$(mktemp -d)
for i in 1 2 3; do
  pdflatex -interaction=nonstopmode -halt-on-error -output-directory="$d" paper/A008781.tex || exit 1
done
printf '%s\n' "$d/A008781.pdf"
```

Install the Lean toolchain specified by `formal/tool.txt` using elan. With that toolchain installed, run

```sh
elan run "$(cat formal/tool.txt)" lean formal/Fringe.lean
```

Lean 4.36.0 and its standard library check eight arithmetic theorems. The axiom reports use subsets of propext, Classical.choice and Quot.sound. The cycle-to-list translation, combinatorial completeness, C implementation and finite results remain outside the formal proofs.

## Citation and license

See [CITATION.cff](CITATION.cff) for Carlo Corti's software and article citations. [GitHub repository](https://github.com/carcorti/A008781) · [Release v1.0.1](https://github.com/carcorti/A008781/releases/tag/v1.0.1) · [Zenodo series DOI](https://doi.org/10.5281/zenodo.25745641)

The DOI identifies all releases. For reproducibility, cite the specific release used and its version DOI from Zenodo.

The author's [LICENSE](LICENSE) is MIT + NO CLAUDE (MITNC-1.0, LicenseRef-MITNC-1.0). Consult its full terms, including exclusions. Third-party references are cited in the paper and remain with their respective rights holders.
