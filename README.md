# Userspace

[![C/C++ CI](https://github.com/0Nera/synapseos-userspace/actions/workflows/ci.yml/badge.svg)](https://github.com/0Nera/synapseos-userspace/actions/workflows/ci.yml)

Пространство пользователя Синапс ОС и примеры программ.

## Build

Установка зависимостей:
```bash
sudo apt update
sudo apt install -y qemu-system-x86 curl make nasm gcc mtools
```

Сборка осуществляется при помощи:
```bash
make -C apps
```

Исполняемые файлы будут находиться в директории `apps/apps-bin`:
```bash
tree apps/apps-bin/
```

```text
apps/apps-bin/
├── doom
├── hello
├── init
├── shell
├── synfetch
├── tel
└── tests

1 directory, 7 files
```


## Копирование ПО в образ

```bash
mcopy -o -i x86_64.hdd@@1M -s apps/apps-bin/* ::/apps/
```

## Обновление настроек

```bash
mcopy -o -i x86_64.hdd@@1M -s settings.ini ::/
```