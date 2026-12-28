# Vault layout

```
vault/
  manifest.json          # game, iso_path, serial, identity_source
  gallery.html
  sessions/
    sess-<unix_ms>/
      meta.json
      index.csv
      sheet.png
      gallery.html
      frames/000001.png
```

`index.csv` columns: `seq,crc,path,ts_ms,kept,phash,reason`

`reason` is one of `first`, `new`, `crc`, `near`, `force`, `hotkey`, `share`, `stdin`.
