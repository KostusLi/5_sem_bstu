using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace ClinicCleanApp.Application;

public sealed class ClinicInputException(string message) : Exception(message);

internal static class ClinicInput
{
    private static readonly TimeZoneInfo ClinicZone = TimeZoneInfo.FindSystemTimeZoneById("Europe/Minsk");

    public static DateTime Today => TimeZoneInfo.ConvertTimeFromUtc(DateTime.UtcNow, ClinicZone).Date;

    public static void Require(bool valid, string message)
    {
        if (!valid)
            throw new ClinicInputException(message);
    }

    public static bool Fits(string? value, int byteLimit) =>
        value is null || Encoding.UTF8.GetByteCount(value) <= byteLimit;

    public static string RequiredText(string? value, string field, int byteLimit, int minLength = 1)
    {
        var text = value?.Trim() ?? "";
        Require(text.Length >= minLength && Fits(text, byteLimit) && !text.Any(char.IsControl),
            $"Проверьте поле «{field}»: обязательный текст, до {byteLimit} байт.");
        return text;
    }

    public static string Phone(string? value)
    {
        var text = value?.Trim() ?? "";
        if (text.Length == 0)
            return "";

        var normalized = Regex.Replace(text, @"[ ()-]", "");
        Require(Regex.IsMatch(text, @"^\+?[0-9 ()-]+$") &&
                Regex.IsMatch(normalized, @"^(?:\+?375)?(?:25|29|33|44)[0-9]{7}$"),
            "Введите код 25, 29, 33 или 44 и ещё 7 цифр. Префикс +375 необязателен.");
        return "+375" + normalized[^9..];
    }

    public static string PersonName(string? value)
    {
        var text = RequiredText(value, "ФИО", 150, minLength: 3);
        Require(text.Any(char.IsLetter) && Regex.IsMatch(text, @"^[\p{L}\p{M} .'’\-]+$"),
            "ФИО должно содержать буквы. Допустимы пробелы, дефисы, апострофы и точки для инициалов.");
        return text;
    }

    public static bool ValidPrice(decimal price) =>
        price is >= 0 and <= 99999999.99m && decimal.Round(price, 2) == price;

    public static bool ValidPassword(string? password) =>
        !string.IsNullOrWhiteSpace(password) && password.Length >= 4 && Fits(password, 128);

    public static void Visit(int id, string? complaints, string? diagnosis, string? prescriptions, string? analyses)
    {
        Require(id > 0, "Выберите приём.");
        Require(Fits(complaints, 4000) && Fits(diagnosis, 1000) && Fits(prescriptions, 4000),
            "Сократите текст жалоб, диагноза или назначений.");

        if (string.IsNullOrWhiteSpace(analyses))
            return;
        using var document = ParseJson(analyses, "Результаты анализов должны быть корректным объектом JSON.");
        Require(document.RootElement.ValueKind == JsonValueKind.Object,
            "Результаты анализов должны быть объектом JSON.");
    }

    public static void PricelistJson(string value)
    {
        using var document = ParseJson(value, "Прайс-лист должен содержать корректный JSON.");
        var root = document.RootElement;
        if (root.ValueKind != JsonValueKind.Object || !root.TryGetProperty("services", out var services) ||
            services.ValueKind != JsonValueKind.Array || services.GetArrayLength() == 0)
            throw new ClinicInputException("В JSON нужен непустой массив services.");

        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var position = 0;
        foreach (var service in services.EnumerateArray())
        {
            position++;
            if (service.ValueKind != JsonValueKind.Object ||
                !service.TryGetProperty("specialty_name", out var specialty) || specialty.ValueKind != JsonValueKind.String ||
                !service.TryGetProperty("service_name", out var name) || name.ValueKind != JsonValueKind.String ||
                !service.TryGetProperty("price", out var price) || price.ValueKind != JsonValueKind.Number ||
                !price.TryGetDecimal(out var amount) || !ValidPrice(amount))
                throw new ClinicInputException($"Строка {position}: укажите специальность, название услуги и числовую цену от 0 с точностью до копеек.");

            var specialtyName = RequiredText(specialty.GetString(), $"Специальность, строка {position}", 100);
            var serviceName = RequiredText(name.GetString(), $"Услуга, строка {position}", 200);
            Require(seen.Add(specialtyName + "\0" + serviceName),
                $"Строка {position}: услуга в этой специальности повторяется.");
        }
    }

    private static JsonDocument ParseJson(string value, string message)
    {
        try
        {
            return JsonDocument.Parse(value);
        }
        catch (JsonException)
        {
            throw new ClinicInputException(message);
        }
    }
}
