using System.Globalization;
using System.Security.Claims;
using ClinicCleanApp.Application;
using ClinicCleanApp.Domain;
using ClinicCleanApp.Infrastructure;
using Microsoft.AspNetCore.Authentication;
using Microsoft.AspNetCore.Authentication.Cookies;
using Oracle.ManagedDataAccess.Client;

const string DoctorIdClaim = "clinic_doctor_id";
const string DoctorPolicy = "ClinicDoctor";
var builder = WebApplication.CreateBuilder(args);
builder.Services.AddScoped<IClinicRepository, OracleClinicRepository>();
builder.Services.AddAuthentication(CookieAuthenticationDefaults.AuthenticationScheme)
    .AddCookie(options =>
    {
        options.Cookie.Name = ".ClinicCleanApp.Auth";
        options.Cookie.SameSite = SameSiteMode.Strict;
        options.Cookie.SecurePolicy = CookieSecurePolicy.SameAsRequest;
        options.ExpireTimeSpan = TimeSpan.FromHours(8);
        options.Events.OnRedirectToLogin = context =>
        {
            context.Response.StatusCode = StatusCodes.Status401Unauthorized;
            return context.Response.WriteAsJsonAsync(new { error = "Войдите в систему." });
        };
        options.Events.OnRedirectToAccessDenied = context =>
        {
            context.Response.StatusCode = StatusCodes.Status403Forbidden;
            return context.Response.WriteAsJsonAsync(new { error = "Недостаточно прав для этой операции." });
        };
    });
builder.Services.AddAuthorization(options =>
    options.AddPolicy(DoctorPolicy, policy => policy.RequireAuthenticatedUser()
        .RequireRole("DOCTOR")
        .RequireClaim(DoctorIdClaim)));

var app = builder.Build();

app.Use(async (ctx, next) =>
{
    try
    {
        await next();
    }
    catch (ClinicInputException ex)
    {
        ctx.Response.StatusCode = StatusCodes.Status400BadRequest;
        await ctx.Response.WriteAsJsonAsync(new { error = ex.Message });
    }
    catch (OracleException ex)
    {
        ctx.Response.StatusCode = ex.Number is 20030 or 20033 or 20036 or 20054
            ? StatusCodes.Status403Forbidden
            : StatusCodes.Status400BadRequest;
        var msg = ex.Number == 20013
            ? "Текущий пароль сотрудника неверен. Используйте пароль входа в приложение, а не пароль подключения Oracle."
            : ex.Message.Split('\n')[0];
        await ctx.Response.WriteAsJsonAsync(new { error = msg });
    }
    catch (Exception ex)
    {
        ctx.Response.StatusCode = 500;
        await ctx.Response.WriteAsJsonAsync(new { error = ex.Message });
    }
});

app.UseDefaultFiles();
app.UseStaticFiles(new StaticFileOptions
{
    OnPrepareResponse = ctx =>
    {
        if (ctx.File.Name == "index.html")
            ctx.Context.Response.Headers.CacheControl = "no-store";
    }
});
app.UseAuthentication();
app.UseAuthorization();

app.MapPost("/api/auth/login", async (LoginRequest req, IClinicRepository repo, HttpContext ctx) =>
{
    var user = await repo.AuthenticateAsync(req);
    var claims = new List<Claim>
    {
        new(ClaimTypes.NameIdentifier, user.UserId.ToString(CultureInfo.InvariantCulture)),
        new(ClaimTypes.Role, user.RoleName)
    };
    if (user.DoctorId is int doctorId)
        claims.Add(new Claim(DoctorIdClaim, doctorId.ToString(CultureInfo.InvariantCulture)));

    var identity = new ClaimsIdentity(claims, CookieAuthenticationDefaults.AuthenticationScheme);
    await ctx.SignInAsync(new ClaimsPrincipal(identity));
    return Results.Ok(user);
});

app.MapPost("/api/auth/logout", async (HttpContext ctx) =>
{
    await ctx.SignOutAsync();
    return Results.Ok(new { message = "Сеанс завершен." });
});

app.MapPost("/api/common/change-password", async (ChangePasswordRequest req, ClaimsPrincipal user, IClinicRepository repo) =>
{
    var userId = int.Parse(user.FindFirstValue(ClaimTypes.NameIdentifier)!, CultureInfo.InvariantCulture);
    var role = user.FindFirstValue(ClaimTypes.Role)!;
    if (req.UserId != userId)
        return Results.Forbid();
    ClinicInput.Require(!string.IsNullOrEmpty(req.OldPassword) && ClinicInput.Fits(req.OldPassword, 128),
        "Введите текущий пароль.");
    ClinicInput.Require(ClinicInput.ValidPassword(req.NewPassword),
        "Новый пароль должен содержать не менее 4 символов и занимать до 128 байт.");
    await repo.ChangePasswordAsync(role, req);
    return Results.Ok(new { message = "Пароль успешно изменён через PKG_COMMON.change_password" });
}).RequireAuthorization();

app.MapGet("/api/common/specialties", async (string role, IClinicRepository repo) =>
    Results.Ok(await repo.GetSpecialtiesAsync(role)));

static int? ParseOptInt(string? val) => int.TryParse(val, out var res) ? res : null;

app.MapGet("/api/common/doctors", async (string role, string? specialtyId, IClinicRepository repo) =>
    Results.Ok(await repo.GetDoctorsAsync(role, ParseOptInt(specialtyId))));

app.MapGet("/api/common/pricelist", async (string role, string? specialtyId, IClinicRepository repo) =>
    Results.Ok(await repo.GetPricelistAsync(role, ParseOptInt(specialtyId))));

app.MapGet("/api/common/schedule", async (
    string role, DateTime from, DateTime to, string? specialtyId, string? doctorId, string? status, IClinicRepository repo) =>
    Results.Ok(await repo.GetGeneralScheduleAsync(role, from, to, ParseOptInt(specialtyId), ParseOptInt(doctorId), status)));

var admin = app.MapGroup("/api/admin")
    .RequireAuthorization(policy => policy.RequireAuthenticatedUser().RequireRole("ADMIN"));

admin.MapGet("/staff", async (IClinicRepository repo) =>
    Results.Ok(await repo.GetStaffListAsync()));

admin.MapPost("/staff", async (AddStaffRequest req, IClinicRepository repo) =>
{
    var role = req.RoleName?.Trim().ToUpperInvariant();
    ClinicInput.Require(role is "ADMIN" or "DOCTOR" or "REGISTRAR", "Выберите роль сотрудника.");
    var login = ClinicInput.RequiredText(req.Login, "Логин", 50);
    ClinicInput.Require(!login.Any(char.IsWhiteSpace), "Логин не должен содержать пробелов.");
    ClinicInput.Require(ClinicInput.ValidPassword(req.Password),
        "Пароль должен содержать не менее 4 символов и занимать до 128 байт.");
    ClinicInput.Require(role != "DOCTOR" || req.SpecialtyId is > 0, "Выберите специальность врача.");
    var id = await repo.AddStaffUserAsync(req with
    {
        RoleName = role!, Login = login, FullName = ClinicInput.PersonName(req.FullName),
        Phone = ClinicInput.Phone(req.Phone), SpecialtyId = role == "DOCTOR" ? req.SpecialtyId : null
    });
    return Results.Ok(new { userId = id, message = $"Создана учетная запись сотрудника {req.FullName.Trim()}." });
});

admin.MapPut("/staff", async (UpdateStaffRequest req, IClinicRepository repo) =>
{
    ClinicInput.Require(req.UserId > 0 && req.IsActive is 0 or 1, "Проверьте сотрудника и статус учётной записи.");
    ClinicInput.Require(req.SpecialtyId is null or > 0, "Выберите специальность врача.");
    await repo.UpdateStaffUserAsync(req with { FullName = ClinicInput.PersonName(req.FullName), Phone = ClinicInput.Phone(req.Phone) });
    return Results.Ok(new { message = "Данные сотрудника обновлены" });
});

admin.MapDelete("/staff/{userId:int}", async (int userId, IClinicRepository repo) =>
{
    await repo.DeactivateStaffUserAsync(userId);
    return Results.Ok(new { message = "Учётная запись заблокирована (is_active = 0)" });
});

admin.MapPost("/services", async (ServiceRequest req, IClinicRepository repo) =>
{
    ValidateService(req);
    var id = await repo.AddServiceAsync(req with { ServiceName = req.ServiceName.Trim() });
    return Results.Ok(new { serviceId = id, message = $"Услуга добавлена (ID={id})" });
});

admin.MapPut("/services", async (ServiceRequest req, IClinicRepository repo) =>
{
    ClinicInput.Require(req.ServiceId is > 0, "Выберите услугу для редактирования.");
    ValidateService(req);
    await repo.UpdateServiceAsync(req with { ServiceName = req.ServiceName.Trim() });
    return Results.Ok(new { message = "Услуга обновлена" });
});

static void ValidateService(ServiceRequest req)
{
    ClinicInput.Require(req.SpecialtyId > 0, "Выберите специальность.");
    ClinicInput.RequiredText(req.ServiceName, "Название услуги", 200);
    ClinicInput.Require(ClinicInput.ValidPrice(req.Price), "Введите цену от 0 до 99 999 999,99 с точностью до копеек.");
}

admin.MapDelete("/services/{serviceId:int}", async (int serviceId, IClinicRepository repo) =>
{
    await repo.DeleteServiceAsync(serviceId);
    return Results.Ok(new { message = "Услуга удалена из прайс-листа" });
});

admin.MapGet("/reports/financial", async (DateTime from, DateTime to, IClinicRepository repo) =>
{
    var res = await repo.GetFinancialReportAsync(from, to);
    return Results.Ok(new { rows = res.Rows, elapsedMs = res.ElapsedMs });
});

admin.MapGet("/reports/workload", async (DateTime from, DateTime to, IClinicRepository repo) =>
{
    var res = await repo.GetDoctorWorkloadReportAsync(from, to);
    return Results.Ok(new { rows = res.Rows, elapsedMs = res.ElapsedMs });
});

admin.MapPost("/reports/workload/compare", async (DateTime from, DateTime to, IClinicRepository repo, CancellationToken ct) =>
{
    ClinicInput.Require(from.Date <= to.Date, "Проверьте период отчёта.");
    return Results.Ok(await repo.CompareWorkloadAsync(from, to, ct));
});

admin.MapGet("/reports/trends", async (int yearPrev, int yearCurr, IClinicRepository repo) =>
{
    var res = await repo.GetServiceTrendsReportAsync(yearPrev, yearCurr);
    return Results.Ok(new { rows = res.Rows, elapsedMs = res.ElapsedMs });
});

admin.MapPost("/json/export-pricelist", async (IClinicRepository repo) =>
{
    var json = await repo.ExportPricelistJsonAsync("pricelist_export.json");
    return Results.Ok(new { filename = "/tmp/pricelist_export.json", json });
});

admin.MapPost("/json/export-medcards", async (int? patientId, DateOnly? from, DateOnly? to, IClinicRepository repo) =>
{
    if (from is null || to is null || from.Value > to.Value || to.Value == DateOnly.MaxValue)
        return Results.BadRequest(new { error = "Укажите даты начала и окончания выгрузки в правильном порядке." });
    var json = await repo.ExportMedcardsJsonAsync(patientId, from.Value.ToDateTime(TimeOnly.MinValue),
        to.Value.ToDateTime(TimeOnly.MinValue), "medical_cards_export.json");
    return Results.Ok(new { filename = "/tmp/medical_cards_export.json", json });
});

admin.MapPost("/json/import", async (JsonImportRequest req, IClinicRepository repo) =>
{
    var filename = req.Filename ?? "pricelist_export.json";
    if (req.JsonContent is null)
        ClinicInput.Require(filename.Length <= 255 && System.Text.RegularExpressions.Regex.IsMatch(filename,
            @"^[\p{L}\p{N}_-][\p{L}\p{N}_. -]*\.json$", System.Text.RegularExpressions.RegexOptions.IgnoreCase),
            "Укажите имя JSON-файла без пути.");
    int count = req.JsonContent is not null
        ? await repo.ImportPricelistFromClobAsync(req.JsonContent)
        : await repo.ImportPricelistFromFileAsync(filename);
    return Results.Ok(new { processedRows = count, message = $"Импортировано/обновлено услуг из JSON: {count}" });
});

var doctor = app.MapGroup("/api/doctor").RequireAuthorization(DoctorPolicy);
static int GetDoctorId(ClaimsPrincipal user) =>
    int.Parse(user.FindFirstValue(DoctorIdClaim)!, CultureInfo.InvariantCulture);

doctor.MapGet("/schedule", async (DateTime from, DateTime to, ClaimsPrincipal user, IClinicRepository repo) =>
    Results.Ok(await repo.GetPersonalScheduleAsync(GetDoctorId(user), from, to)));

doctor.MapGet("/services", async (ClaimsPrincipal user, IClinicRepository repo) =>
    Results.Ok(await repo.GetDoctorServicesAsync(GetDoctorId(user))));

doctor.MapGet("/appointment-services/{appointmentId:int}", async (int appointmentId, IClinicRepository repo) =>
    Results.Ok(await repo.GetAppointmentServicesAsync(appointmentId)));

doctor.MapPost("/add-service", async (AddRenderedServiceRequest req, ClaimsPrincipal user, IClinicRepository repo) =>
{
    ClinicInput.Require(req.AppointmentId > 0 && req.ServiceId > 0, "Выберите приём и услугу.");
    ClinicInput.Require(req.Quantity is >= 1 and <= 999, "Введите целое количество услуг от 1 до 999.");
    await repo.AddRenderedServiceAsync(req with { DoctorId = GetDoctorId(user) });
    return Results.Ok(new { message = "Оказанная услуга зафиксирована по цене прайс-листа" });
});

doctor.MapDelete("/appointment-services/{appointmentId:int}/{serviceId:int}",
    async (int appointmentId, int serviceId, ClaimsPrincipal user, IClinicRepository repo) =>
    {
        await repo.RemoveRenderedServiceAsync(GetDoctorId(user), appointmentId, serviceId);
        return Results.Ok(new { message = "Услуга удалена из приёма." });
    });

doctor.MapPost("/complete", async (CompleteAppointmentRequest req, ClaimsPrincipal user, IClinicRepository repo) =>
{
    ClinicInput.Visit(req.AppointmentId, req.Complaints, req.Diagnosis, req.Prescriptions, req.AnalysesJson);
    await repo.CompleteAppointmentAsync(req with { DoctorId = GetDoctorId(user) });
    return Results.Ok(new { message = "Приём завершён и запись внесена в ЭМК." });
});

doctor.MapPost("/no-show/{appointmentId:int}", async (int appointmentId, ClaimsPrincipal user, IClinicRepository repo) =>
{
    await repo.MarkNoShowAsync(appointmentId, GetDoctorId(user));
    return Results.Ok(new { message = "Неявка пациента отмечена." });
});

doctor.MapPut("/medcard", async (UpdateMedicalRecordRequest req, ClaimsPrincipal user, IClinicRepository repo) =>
{
    ClinicInput.Visit(req.AppointmentId, req.Complaints, req.Diagnosis, req.Prescriptions, req.AnalysesJson);
    await repo.UpdateMedicalRecordAsync(GetDoctorId(user), req);
    return Results.Ok(new { message = "Электронная медкарта пациента обновлена" });
});

doctor.MapGet("/patients", async (string? query, IClinicRepository repo) =>
    Results.Ok(await repo.DoctorSearchPatientsAsync(query)));

doctor.MapGet("/medcard/{patientId:int}", async (int patientId, ClaimsPrincipal user, IClinicRepository repo) =>
{
    var doctorId = GetDoctorId(user);
    var visits = await repo.GetPatientMedicalCardAsync(patientId);
    foreach (var visit in visits)
        visit["can_edit"] = Convert.ToInt64(visit["doctor_id"], CultureInfo.InvariantCulture) == doctorId;
    return Results.Ok(visits);
});

var registrar = app.MapGroup("/api/registrar")
    .RequireAuthorization(policy => policy.RequireAuthenticatedUser().RequireRole("REGISTRAR"));

registrar.MapGet("/patients", async (string? query, IClinicRepository repo) =>
    Results.Ok(await repo.RegistrarSearchPatientsAsync(query)));

registrar.MapPost("/patients", async (RegisterPatientRequest req, IClinicRepository repo) =>
{
    ClinicInput.Require(req.BirthDate != default && req.BirthDate.Date <= ClinicInput.Today,
        "Введите дату рождения, которая не позже сегодняшней.");
    var passport = req.PolicyNumber?.Trim().ToUpperInvariant() ?? "";
    ClinicInput.Require(System.Text.RegularExpressions.Regex.IsMatch(passport, "^[A-Z0-9]{14}$"),
        "Идентификационный номер паспорта должен содержать 14 латинских букв и цифр.");
    var id = await repo.RegisterPatientAsync(req with
    {
        FullName = ClinicInput.PersonName(req.FullName), Phone = ClinicInput.Phone(req.Phone), PolicyNumber = passport
    });
    return Results.Ok(new { patientId = id, message = $"Зарегистрирована карточка пациента {req.FullName.Trim()}." });
});

registrar.MapPost("/book", async (BookSlotRequest req, IClinicRepository repo) =>
{
    ClinicInput.Require(req.AppointmentId > 0 && req.PatientId > 0, "Выберите пациента и слот.");
    await repo.BookAppointmentAsync(req);
    return Results.Ok(new { message = "Пациент записан на приём." });
});

registrar.MapPost("/cancel/{appointmentId:int}", async (int appointmentId, IClinicRepository repo) =>
{
    await repo.CancelAppointmentAsync(appointmentId);
    return Results.Ok(new { message = "Запись на приём отменена." });
});

registrar.MapPost("/withdraw/{appointmentId:int}", async (int appointmentId, IClinicRepository repo) =>
{
    await repo.WithdrawSlotAsync(appointmentId);
    return Results.Ok(new { message = "Слот снят с расписания." });
});

registrar.MapPost("/restore/{appointmentId:int}", async (int appointmentId, IClinicRepository repo) =>
{
    await repo.RestoreSlotAsync(appointmentId);
    return Results.Ok(new { message = "Слот возвращён в расписание и доступен для записи." });
});

registrar.MapPost("/no-show/{appointmentId:int}", async (int appointmentId, IClinicRepository repo) =>
{
    await repo.MarkNoShowAsync(appointmentId);
    return Results.Ok(new { message = "Неявка пациента отмечена." });
});

registrar.MapGet("/unbilled", async (IClinicRepository repo) =>
    Results.Ok(await repo.GetUnbilledAppointmentsAsync()));

registrar.MapPost("/invoices", async (CreateInvoiceRequest req, IClinicRepository repo) =>
{
    ClinicInput.Require(req.AppointmentId > 0, "Выберите завершённый приём.");
    ClinicInput.Require(req.DiscountPercent is >= 0 and <= 100 && decimal.Round(req.DiscountPercent, 2) == req.DiscountPercent,
        "Введите скидку от 0 до 100 % с точностью до двух знаков.");
    var id = await repo.CreateInvoiceAsync(req);
    return Results.Ok(new { paymentId = id, message = $"Счёт №{id} оформлен (итоговая сумма рассчитана виртуальным столбцом)" });
});

registrar.MapPost("/invoices/{paymentId:int}/pay", async (int paymentId, IClinicRepository repo) =>
{
    await repo.ConfirmPaymentAsync(paymentId);
    return Results.Ok(new { message = $"Оплата по счёту №{paymentId} зафиксирована (PAID)" });
});

registrar.MapGet("/invoices", async (string? patientId, string? status, IClinicRepository repo) =>
    Results.Ok(await repo.GetInvoicesAsync(ParseOptInt(patientId), status)));

app.Run();
