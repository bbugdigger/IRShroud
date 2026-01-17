Current Problems:
- basic block splitting doesnt seem to work at all!

- bcfg (Breaking control flow) seems to just add a wrapper function around the actual implementation; pass the image (on omvll) before and after to opencode to implement correctly

- custom calling convention also doesnt seem to work

- improve opaque predicates by daax recommendation
  - you can make sufficient/interesting opaque predicates based on undocumented or poorly documented side effects of instructions (checkout zotero and link in it!)

- improve mba by adding polinomial mba's
  - https://github.com/nhpcc502/MBA-Obfuscator
  - https://github.com/red40maxxer/jargonaut
  - https://github.com/plzin/mba
 
- Encrypted jump tables (for hardening indirect branches)
  - https://peterr.dev/blogs/zyrox/llvm-obfuscator-part-three/




CFF Hardening:
 Full Zyrox approach + Bogus blocks + State splitting + Multi-level dispatch

 ---
 Architecture Overview

 Original Function:
     entry -> A -> B -> C -> return

 Obfuscated Function:
     entry -> [init state_lo, state_hi] -> dispatcher

     dispatcher -> cond1 -> cond2 -> ... -> condN -> bogus_check -> default
                     |        |             |            |
                     v        v             v            v
                  block_A  block_B     block_N    (opaque predicate)
                     |        |             |            |
                     +--------+-------------+------------+
                                    |
                     [siphash(state_lo ^ state_hi, keys...)]
                                    |
                               dispatcher

 ---

 For the CFF implementation, which hardening features do you want to include beyond the core Zyrox approach?

❯ 1. Full Zyrox (Recommended)
     SipHash, opaque transforms, function resolvers, global state vars - proven effective
  2. Zyrox + Bogus Blocks
     Add fake blocks with opaque predicates for extra confusion
  3. Minimal (No SipHash)
     Just chained if-else with opaque transforms, simpler but weaker
  4. Maximum Hardening
     Everything: SipHash, bogus blocks, state splitting, multi-level dispatch
  5. Type something.
