# Selected local conversion check records

Transcribed from the final review bundle's existing R11 and R13 comparison logs. No new conversion was run.

## R11 direct BF16 conversion

| Tensor | Avoided intermediate copy (bytes) | Compared BF16 bytes | Result |
|---|---:|---:|---|
| blocks.0.attn.qkv_proj.weight | 231211008 | 231211008 | identical |
| blocks.0.mlp.fc1.weight | 308281344 | 308281344 | identical |
| blocks.49.attn.out_proj.weight | 77070336 | 77070336 | identical |
| blocks.49.mlp.fc2.weight | 154140672 | 154140672 | identical |

Logged group size: 256.

## R13 preconverted H3AC comparison

For each of blocks 0 and 49, the original check recorded identical INT8 data and scale bytes for these four fields:

| Tensor suffix | INT8 bytes | Scale bytes |
|---|---:|---:|
| attn.qkv_proj.weight | 115605504 | 86016 |
| attn.out_proj.weight | 38535168 | 21504 |
| mlp.fc1.weight | 154140672 | 114688 |
| mlp.fc2.weight | 77070336 | 21504 |

Eight sample comparisons, not whole-model parity. The direct-preload run still failed (see [R13P](R13P.json)).
