# Задание 8 (UDP RAW-сокеты)

Иван Горбунов  
Подгруппа: 1

Программа захватывает Ethernet-кадры через RAW-сокет и фильтрует UDP-сегменты чата или DNS.

## Сборка

```bash
make
```

## Просмотр сетевых интерфейсов

```bash
ip -br link
```

## Запуск

```bash
sudo ./udp_capture -i <интерфейс> -f <chat|dns> [-p <UDP-порт>]
```

Ключ `-p` необязателен и переопределяет стандартный порт фильтра.

Захват сообщений чата из задания 6 на мосту Docker:

```bash
sudo ./udp_capture -i docker0 -f chat
```

## Проверка фильтра чата

Фильтр Wireshark:

```text
udp.port == 50000
```

Клиенты задания 6 запускаются в отдельных терминалах:

```bash
cd ../06
./docker-run.sh Ivan
./docker-run.sh Oleg
```

## Проверка фильтра DNS

Захват DNS-сегментов на мосту Docker:

```bash
sudo ./udp_capture -i docker0 -f dns
```

Фильтр Wireshark:

```text
udp.port == 53
```

Создание временного контейнера Ubuntu и вход в `sh`:

```bash
docker run --rm -it ubuntu:24.04 sh
```

Установка утилиты `dig` внутри контейнера:

```bash
apt update
apt install -y dnsutils
```

Отправка DNS-запроса через UDP:

```bash
dig +notcp @8.8.8.8 example.com
```

### Чат задания 6

![Результат программы для чата](screenshots/chat-program.jpg)

![Тот же сегмент в Wireshark](screenshots/chat-wireshark.jpg)

### DNS

![Результат программы для DNS](screenshots/dns-program.jpg)

![Тот же сегмент в Wireshark](screenshots/dns-wireshark.jpg)

## Очистка сборки

```bash
make clean
```
