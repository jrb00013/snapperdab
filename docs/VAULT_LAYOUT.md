# Vault layout

```
vault/
  manifest.json
  sessions/
    sess-<unix_ms>/
      meta.json
      index.csv
      frames/000001.png
```

`index.csv` columns: `seq,crc,path,ts_ms,kept`
