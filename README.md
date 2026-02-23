# CurrencyCLI

Консольная утилита для получения курса валюты в рублях от ЦБ РФ на конкретную дату или временной диапазон.

## Возможности

- Получение курса валюты по коду `CharCode` (например: `USD`, `EUR`, `CNY`).
- Поддержка одной даты (`--Date=...`) и диапазона дат (`--DateDate=...`).
- Расчёт стоимости `Vnom` единиц валюты в рублях:
    - В XML ЦБ РФ поле `Value` задаёт **стоимость `Nominal` единиц валюты в рублях**.
    - Итоговая формула:
        - `rub = Vnom * (Value / Nominal)`
- Вывод результата в консоль или дописывание в файл.
- Вывод списка всех поддерживаемых кодов валют (`--List`) за выбранную дату (или за сегодня по умолчанию).

## Использование:

CurrencyCLI --Vname=<CHARCODE> [--Vnom=<AMOUNT>] --Date=<DD.MM.YYYY|DD/MM/YYYY>\
CurrencyCLI --Vname=<CHARCODE> [--Vnom=<AMOUNT>] --DateDate=<DD.MM.YYYY-DD.MM.YYYY|DD/MM/YYYY-DD/MM/YYYY>\
CurrencyCLI --List\
CurrencyCLI --List --Date=<DD.MM.YYYY|DD/MM/YYYY>

Примеры:\
```.\CurrencyCLI.exe --Vname=USD --Vnom=100 --Date=23.02.2026```\
```.\CurrencyCLI.exe --Vname=EUR --Vnom=10 --DateDate=23.02.2026-23.02.2026 --FileName=eur.txt```


### [Источник данных](https://www.cbr.ru/statistics/data-service/APIdocumentation/)
### [Открытые API от ЦБ РФ](https://www.cbr.ru/fintech/api/)