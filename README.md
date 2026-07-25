# Userspace

Пространство пользователя Синапс ОС и примеры программ.

## Build

Сборка осуществляется при помощи:
```bash
make -C apps
```

Исполняемые файлы будут находиться в директории `apps/apps-bin`:
```bash
tree apps/apps-bin/
```

> apps/apps-bin/
> ├── addr2line
> ├── doom
> ├── hello
> ├── init
> ├── shell
> ├── synfetch
> └── tests
> 
> 1 directory, 7 files

## Копирование ПО в образ

```bash
mcopy -o -i x86_64.hdd@@1M -s apps/apps-bin/* ::/apps/
```