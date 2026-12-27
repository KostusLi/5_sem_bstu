using System.Data;
using System.Diagnostics;
using ClinicCleanApp.Application;
using ClinicCleanApp.Domain;
using Oracle.ManagedDataAccess.Client;
using Oracle.ManagedDataAccess.Types;

namespace ClinicCleanApp.Infrastructure;

public class OracleClinicRepository : IClinicRepository
{
    private readonly IConfiguration _config;

    public OracleClinicRepository(IConfiguration config)
    {
        _config = config;
    }

    private OracleConnection CreateConnection(string role)
    {
        var key = (role ?? "ADMIN").ToUpperInvariant() switch
        {
            "DOCTOR" => "DOCTOR",
            "REGISTRAR" => "REGISTRAR",
            _ => "ADMIN"
        };
        var connStr = _config.GetConnectionString(key)
            ?? throw new InvalidOperationException($"Connection string '{key}' not found.");
        return new OracleConnection(connStr);
    }

    private static int? GetOutInt(OracleParameter p)
    {
        if (p.Value == null || p.Value == DBNull.Value) return null;
        if (p.Value is OracleDecimal od) return od.IsNull ? null : od.ToInt32();
        return Convert.ToInt32(p.Value);
    }

    private static string GetOutString(OracleParameter p)
    {
        if (p.Value == null || p.Value == DBNull.Value) return string.Empty;
        if (p.Value is OracleString os) return os.IsNull ? string.Empty : os.Value;
        if (p.Value is OracleClob oc) return oc.IsNull ? string.Empty : oc.Value;
        return p.Value.ToString() ?? string.Empty;
    }

    private static List<Dictionary<string, object?>> ReadCursor(OracleDataReader reader)
    {
        var list = new List<Dictionary<string, object?>>();
        while (reader.Read())
        {
            var row = new Dictionary<string, object?>();
            for (int i = 0; i < reader.FieldCount; i++)
            {
                var colName = reader.GetName(i).ToLowerInvariant();
                if (reader.IsDBNull(i))
                {
                    row[colName] = null;
                    continue;
                }

                var val = reader.GetValue(i);
                row[colName] = val switch
                {
                    OracleDecimal od => od.IsNull ? null : od.Value,
                    OracleDate odate => odate.IsNull ? null : odate.Value.ToString("yyyy-MM-dd HH:mm"),
                    OracleTimeStamp ots => ots.IsNull ? null : ots.Value.ToString("yyyy-MM-dd HH:mm"),
                    DateTime dt => dt.TimeOfDay.TotalSeconds == 0
                        ? dt.ToString("yyyy-MM-dd")
                        : dt.ToString("yyyy-MM-dd HH:mm"),
                    _ => val
                };
            }
            list.Add(row);
        }
        return list;
    }

    private async Task<List<Dictionary<string, object?>>> ExecuteCursorProcAsync(
        string role,
        string procedureName,
        Action<OracleCommand>? configureParams = null)
    {
        await using var conn = CreateConnection(role);
        await conn.OpenAsync();
        await using var cmd = new OracleCommand(procedureName, conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };

        configureParams?.Invoke(cmd);
        cmd.Parameters.Add("p_cursor", OracleDbType.RefCursor, ParameterDirection.Output);

        await using var reader = await cmd.ExecuteReaderAsync();
        return ReadCursor(reader);
    }


    public async Task<AuthResponse> AuthenticateAsync(LoginRequest req)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_COMMON.authenticate_user", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };

        cmd.Parameters.Add("p_login", OracleDbType.Varchar2, req.Login, ParameterDirection.Input);
        cmd.Parameters.Add("p_password", OracleDbType.Varchar2, req.Password, ParameterDirection.Input);
        var pUserId = cmd.Parameters.Add("p_user_id", OracleDbType.Decimal, ParameterDirection.Output);
        var pRole = cmd.Parameters.Add("p_role_name", OracleDbType.Varchar2, 50, null, ParameterDirection.Output);
        var pName = cmd.Parameters.Add("p_full_name", OracleDbType.Varchar2, 200, null, ParameterDirection.Output);
        var pDocId = cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, ParameterDirection.Output);

        await cmd.ExecuteNonQueryAsync();

        return new AuthResponse(
            GetOutInt(pUserId) ?? 0,
            GetOutString(pRole),
            GetOutString(pName),
            GetOutInt(pDocId)
        );
    }

    public async Task ChangePasswordAsync(string role, ChangePasswordRequest req)
    {
        await using var conn = CreateConnection(role);
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_COMMON.change_password", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_user_id", OracleDbType.Decimal, req.UserId, ParameterDirection.Input);
        cmd.Parameters.Add("p_old_password", OracleDbType.Varchar2, req.OldPassword, ParameterDirection.Input);
        cmd.Parameters.Add("p_new_password", OracleDbType.Varchar2, req.NewPassword, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public Task<List<Dictionary<string, object?>>> GetPricelistAsync(string role, int? specialtyId) =>
        ExecuteCursorProcAsync(role, "PKG_COMMON.get_pricelist", cmd =>
        {
            cmd.Parameters.Add("p_specialty_id", OracleDbType.Decimal, (object?)specialtyId ?? DBNull.Value, ParameterDirection.Input);
        });

    public Task<List<Dictionary<string, object?>>> GetGeneralScheduleAsync(
        string role, DateTime from, DateTime to, int? specialtyId, int? doctorId, string? status) =>
        ExecuteCursorProcAsync(role, "PKG_COMMON.get_general_schedule", cmd =>
        {
            cmd.Parameters.Add("p_date_from", OracleDbType.Date, from.Date, ParameterDirection.Input);
            cmd.Parameters.Add("p_date_to", OracleDbType.Date, to.Date, ParameterDirection.Input);
            cmd.Parameters.Add("p_specialty_id", OracleDbType.Decimal, (object?)specialtyId ?? DBNull.Value, ParameterDirection.Input);
            cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, (object?)doctorId ?? DBNull.Value, ParameterDirection.Input);
            cmd.Parameters.Add("p_status", OracleDbType.Varchar2, string.IsNullOrWhiteSpace(status) ? DBNull.Value : status, ParameterDirection.Input);
        });

    public Task<List<Dictionary<string, object?>>> GetSpecialtiesAsync(string role) =>
        ExecuteCursorProcAsync(role, "PKG_COMMON.get_specialties");

    public Task<List<Dictionary<string, object?>>> GetDoctorsAsync(string role, int? specialtyId) =>
        ExecuteCursorProcAsync(role, "PKG_COMMON.get_doctors", cmd =>
        {
            cmd.Parameters.Add("p_specialty_id", OracleDbType.Decimal, (object?)specialtyId ?? DBNull.Value, ParameterDirection.Input);
        });


    public Task<List<Dictionary<string, object?>>> GetStaffListAsync() =>
        ExecuteCursorProcAsync("ADMIN", "PKG_ADMIN.get_staff_list");

    public async Task<int> AddStaffUserAsync(AddStaffRequest req)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_ADMIN.add_staff_user", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_role_name", OracleDbType.Varchar2, req.RoleName, ParameterDirection.Input);
        cmd.Parameters.Add("p_login", OracleDbType.Varchar2, req.Login, ParameterDirection.Input);
        cmd.Parameters.Add("p_password", OracleDbType.Varchar2, req.Password, ParameterDirection.Input);
        cmd.Parameters.Add("p_full_name", OracleDbType.Varchar2, req.FullName, ParameterDirection.Input);
        cmd.Parameters.Add("p_phone", OracleDbType.Varchar2, req.Phone, ParameterDirection.Input);
        cmd.Parameters.Add("p_specialty_id", OracleDbType.Decimal, (object?)req.SpecialtyId ?? DBNull.Value, ParameterDirection.Input);
        var pNewId = cmd.Parameters.Add("p_new_user_id", OracleDbType.Decimal, ParameterDirection.Output);

        await cmd.ExecuteNonQueryAsync();
        return GetOutInt(pNewId) ?? 0;
    }

    public async Task UpdateStaffUserAsync(UpdateStaffRequest req)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_ADMIN.update_staff_user", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_user_id", OracleDbType.Decimal, req.UserId, ParameterDirection.Input);
        cmd.Parameters.Add("p_full_name", OracleDbType.Varchar2, req.FullName, ParameterDirection.Input);
        cmd.Parameters.Add("p_phone", OracleDbType.Varchar2, req.Phone, ParameterDirection.Input);
        cmd.Parameters.Add("p_specialty_id", OracleDbType.Decimal, (object?)req.SpecialtyId ?? DBNull.Value, ParameterDirection.Input);
        cmd.Parameters.Add("p_is_active", OracleDbType.Decimal, req.IsActive, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public async Task DeactivateStaffUserAsync(int userId)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_ADMIN.deactivate_staff_user", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_user_id", OracleDbType.Decimal, userId, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public async Task<int> AddServiceAsync(ServiceRequest req)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_ADMIN.add_service", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_specialty_id", OracleDbType.Decimal, req.SpecialtyId, ParameterDirection.Input);
        cmd.Parameters.Add("p_service_name", OracleDbType.Varchar2, req.ServiceName, ParameterDirection.Input);
        cmd.Parameters.Add("p_price", OracleDbType.Decimal, req.Price, ParameterDirection.Input);
        var pId = cmd.Parameters.Add("p_service_id", OracleDbType.Decimal, ParameterDirection.Output);

        await cmd.ExecuteNonQueryAsync();
        return GetOutInt(pId) ?? 0;
    }

    public async Task UpdateServiceAsync(ServiceRequest req)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_ADMIN.update_service", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_service_id", OracleDbType.Decimal, req.ServiceId, ParameterDirection.Input);
        cmd.Parameters.Add("p_service_name", OracleDbType.Varchar2, req.ServiceName, ParameterDirection.Input);
        cmd.Parameters.Add("p_price", OracleDbType.Decimal, req.Price, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public async Task DeleteServiceAsync(int serviceId)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_ADMIN.delete_service", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_service_id", OracleDbType.Decimal, serviceId, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public async Task<(List<Dictionary<string, object?>> Rows, double ElapsedMs)> GetFinancialReportAsync(DateTime from, DateTime to)
    {
        var sw = Stopwatch.StartNew();
        var rows = await ExecuteCursorProcAsync("ADMIN", "PKG_ADMIN.report_financial_by_specialty", cmd =>
        {
            cmd.Parameters.Add("p_date_from", OracleDbType.Date, from.Date, ParameterDirection.Input);
            cmd.Parameters.Add("p_date_to", OracleDbType.Date, to.Date, ParameterDirection.Input);
        });
        sw.Stop();
        return (rows, Math.Round(sw.Elapsed.TotalMilliseconds, 2));
    }

    public async Task<(List<Dictionary<string, object?>> Rows, double ElapsedMs)> GetDoctorWorkloadReportAsync(DateTime from, DateTime to)
    {
        var sw = Stopwatch.StartNew();
        var rows = await ExecuteCursorProcAsync("ADMIN", WorkloadProcedure, cmd => BindWorkload(cmd, from, to));
        sw.Stop();
        return (rows, Math.Round(sw.Elapsed.TotalMilliseconds, 2));
    }

    private const string WorkloadProcedure = "PKG_ADMIN.report_doctor_workload";

    private static void BindWorkload(OracleCommand cmd, DateTime from, DateTime to)
    {
        cmd.Parameters.Add("p_date_from", OracleDbType.Date, from.Date, ParameterDirection.Input);
        cmd.Parameters.Add("p_date_to", OracleDbType.Date, to.Date, ParameterDirection.Input);
    }

    public async Task<WorkloadComparison> CompareWorkloadAsync(DateTime from, DateTime to, CancellationToken cancellationToken)
    {
        var settings = new OracleConnectionStringBuilder(_config.GetConnectionString("ADMIN")
            ?? throw new InvalidOperationException("ADMIN connection missing.")) { Pooling = false };
        await using var conn = new OracleConnection(settings.ConnectionString);
        await conn.OpenAsync(cancellationToken);
        await using var mode = conn.CreateCommand();
        await using var report = new OracleCommand(WorkloadProcedure, conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        BindWorkload(report, from, to);
        report.Parameters.Add("p_cursor", OracleDbType.RefCursor, ParameterDirection.Output);

        var off = new List<double>();
        var enabled = new List<double>();
        List<Dictionary<string, object?>>? baseline = null;
        bool same = true;
        for (int cycle = 0; cycle < 3; cycle++)
        {
            foreach (bool allowIm in new[] { false, true, true, false })
            {
                cancellationToken.ThrowIfCancellationRequested();
                mode.CommandText = allowIm ? "ALTER SESSION SET INMEMORY_QUERY = ENABLE"
                                           : "ALTER SESSION SET INMEMORY_QUERY = DISABLE";
                await mode.ExecuteNonQueryAsync(cancellationToken);
                var sw = Stopwatch.StartNew();
                await using var reader = await report.ExecuteReaderAsync(cancellationToken);
                var rows = ReadCursor(reader);
                sw.Stop();
                if (cycle == 0) continue;
                (allowIm ? enabled : off).Add(sw.Elapsed.TotalMilliseconds);
                baseline ??= rows;
                same &= baseline.Count == rows.Count && baseline.OrderBy(r => r["doctor_id"])
                    .Zip(rows.OrderBy(r => r["doctor_id"]))
                    .All(pair => pair.First.Count == pair.Second.Count &&
                        pair.First.All(field => pair.Second.TryGetValue(field.Key, out var value)
                            && Equals(field.Value, value)));
            }
        }
        return new WorkloadComparison(baseline!, Math.Round(off.Average(), 2),
            Math.Round(enabled.Average(), 2), off.Count, same);
    }

    public async Task<(List<Dictionary<string, object?>> Rows, double ElapsedMs)> GetServiceTrendsReportAsync(int yearPrev, int yearCurr)
    {
        var sw = Stopwatch.StartNew();
        var rows = await ExecuteCursorProcAsync("ADMIN", "PKG_ADMIN.report_service_trends", cmd =>
        {
            cmd.Parameters.Add("p_year_prev", OracleDbType.Decimal, yearPrev, ParameterDirection.Input);
            cmd.Parameters.Add("p_year_curr", OracleDbType.Decimal, yearCurr, ParameterDirection.Input);
        });
        sw.Stop();
        return (rows, Math.Round(sw.Elapsed.TotalMilliseconds, 2));
    }


    private async Task<string> ReadJsonFileViaProcAsync(OracleConnection conn, string filename)
    {
        await using var cmd = new OracleCommand("PKG_JSON_IO.get_json_file_content", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_filename", OracleDbType.Varchar2, filename, ParameterDirection.Input);
        var pClob = cmd.Parameters.Add("p_json_clob", OracleDbType.Clob, ParameterDirection.Output);
        await cmd.ExecuteNonQueryAsync();
        return GetOutString(pClob);
    }

    public async Task<string> ExportPricelistJsonAsync(string filename)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_JSON_IO.export_pricelist_to_file", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_filename", OracleDbType.Varchar2, filename, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();

        return await ReadJsonFileViaProcAsync(conn, filename);
    }

    private static readonly SemaphoreSlim MedcardsExportLock = new(1, 1);

    public async Task<string> ExportMedcardsJsonAsync(int? patientId, DateTime from, DateTime to, string filename)
    {
        await MedcardsExportLock.WaitAsync();
        try
        {
            return await WriteAndReadMedcardsExportAsync(patientId, from, to, filename);
        }
        finally
        {
            MedcardsExportLock.Release();
        }
    }

    private async Task<string> WriteAndReadMedcardsExportAsync(int? patientId, DateTime from, DateTime to, string filename)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_JSON_IO.export_medcards_to_file", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_patient_id", OracleDbType.Decimal, (object?)patientId ?? DBNull.Value, ParameterDirection.Input);
        cmd.Parameters.Add("p_filename", OracleDbType.Varchar2, filename, ParameterDirection.Input);
        cmd.Parameters.Add("p_date_from", OracleDbType.Date, from.Date, ParameterDirection.Input);
        cmd.Parameters.Add("p_date_to", OracleDbType.Date, to.Date, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();

        return await ReadJsonFileViaProcAsync(conn, filename);
    }

    public async Task<int> ImportPricelistFromFileAsync(string filename)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        var jsonContent = await ReadJsonFileViaProcAsync(conn, filename);
        return await ImportPricelistAsync(conn, jsonContent);
    }

    public async Task<int> ImportPricelistFromClobAsync(string jsonContent)
    {
        await using var conn = CreateConnection("ADMIN");
        await conn.OpenAsync();
        return await ImportPricelistAsync(conn, jsonContent);
    }

    private static async Task<int> ImportPricelistAsync(OracleConnection conn, string jsonContent)
    {
        ClinicInput.PricelistJson(jsonContent);
        await using var cmd = new OracleCommand("PKG_JSON_IO.import_pricelist_from_clob", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_json_data", OracleDbType.Clob, jsonContent, ParameterDirection.Input);
        var pRows = cmd.Parameters.Add("p_processed_rows", OracleDbType.Decimal, ParameterDirection.Output);
        await cmd.ExecuteNonQueryAsync();
        return GetOutInt(pRows) ?? 0;
    }


    public Task<List<Dictionary<string, object?>>> GetPersonalScheduleAsync(int doctorId, DateTime from, DateTime to) =>
        ExecuteCursorProcAsync("DOCTOR", "PKG_DOCTOR.get_personal_schedule", cmd =>
        {
            cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, doctorId, ParameterDirection.Input);
            cmd.Parameters.Add("p_date_from", OracleDbType.Date, from.Date, ParameterDirection.Input);
            cmd.Parameters.Add("p_date_to", OracleDbType.Date, to.Date, ParameterDirection.Input);
        });

    public async Task AddRenderedServiceAsync(AddRenderedServiceRequest req)
    {
        await using var conn = CreateConnection("DOCTOR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_DOCTOR.add_rendered_service", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, req.DoctorId, ParameterDirection.Input);
        cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, req.AppointmentId, ParameterDirection.Input);
        cmd.Parameters.Add("p_service_id", OracleDbType.Decimal, req.ServiceId, ParameterDirection.Input);
        cmd.Parameters.Add("p_quantity", OracleDbType.Decimal, req.Quantity, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public Task<List<Dictionary<string, object?>>> GetDoctorServicesAsync(int doctorId) =>
        ExecuteCursorProcAsync("DOCTOR", "PKG_DOCTOR.get_specialty_services", cmd =>
        {
            cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, doctorId, ParameterDirection.Input);
        });

    public async Task RemoveRenderedServiceAsync(int doctorId, int appointmentId, int serviceId)
    {
        await using var conn = CreateConnection("DOCTOR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_DOCTOR.remove_rendered_service", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, doctorId, ParameterDirection.Input);
        cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, appointmentId, ParameterDirection.Input);
        cmd.Parameters.Add("p_service_id", OracleDbType.Decimal, serviceId, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public Task<List<Dictionary<string, object?>>> GetAppointmentServicesAsync(int appointmentId) =>
        ExecuteCursorProcAsync("DOCTOR", "PKG_DOCTOR.get_appointment_services", cmd =>
        {
            cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, appointmentId, ParameterDirection.Input);
        });

    public async Task CompleteAppointmentAsync(CompleteAppointmentRequest req)
    {
        await using var conn = CreateConnection("DOCTOR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_DOCTOR.complete_appointment", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, req.DoctorId, ParameterDirection.Input);
        cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, req.AppointmentId, ParameterDirection.Input);
        cmd.Parameters.Add("p_complaints", OracleDbType.Varchar2, req.Complaints, ParameterDirection.Input);
        cmd.Parameters.Add("p_diagnosis", OracleDbType.Varchar2, req.Diagnosis, ParameterDirection.Input);
        cmd.Parameters.Add("p_prescriptions", OracleDbType.Varchar2, req.Prescriptions, ParameterDirection.Input);
        cmd.Parameters.Add("p_analyses_json", OracleDbType.Clob,
            string.IsNullOrWhiteSpace(req.AnalysesJson) ? DBNull.Value : req.AnalysesJson, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public Task<List<Dictionary<string, object?>>> GetPatientMedicalCardAsync(int patientId) =>
        ExecuteCursorProcAsync("DOCTOR", "PKG_DOCTOR.get_patient_medical_card", cmd =>
        {
            cmd.Parameters.Add("p_patient_id", OracleDbType.Decimal, patientId, ParameterDirection.Input);
        });

    public async Task UpdateMedicalRecordAsync(int doctorId, UpdateMedicalRecordRequest req)
    {
        await using var conn = CreateConnection("DOCTOR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_DOCTOR.update_medical_record", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, doctorId, ParameterDirection.Input);
        cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, req.AppointmentId, ParameterDirection.Input);
        cmd.Parameters.Add("p_complaints", OracleDbType.Varchar2, req.Complaints, ParameterDirection.Input);
        cmd.Parameters.Add("p_diagnosis", OracleDbType.Varchar2, req.Diagnosis, ParameterDirection.Input);
        cmd.Parameters.Add("p_prescriptions", OracleDbType.Varchar2, req.Prescriptions, ParameterDirection.Input);
        cmd.Parameters.Add("p_analyses_json", OracleDbType.Clob,
            string.IsNullOrWhiteSpace(req.AnalysesJson) ? DBNull.Value : req.AnalysesJson, ParameterDirection.Input);
        cmd.Parameters.Add("p_replace_analyses", OracleDbType.Decimal, req.ReplaceAnalyses ? 1 : 0, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public Task<List<Dictionary<string, object?>>> DoctorSearchPatientsAsync(string? query) =>
        ExecuteCursorProcAsync("DOCTOR", "PKG_DOCTOR.search_patients", cmd =>
        {
            cmd.Parameters.Add("p_search_query", OracleDbType.Varchar2,
                string.IsNullOrWhiteSpace(query) ? DBNull.Value : query, ParameterDirection.Input);
        });


    public async Task<int> RegisterPatientAsync(RegisterPatientRequest req)
    {
        await using var conn = CreateConnection("REGISTRAR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_REGISTRAR.register_patient", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_full_name", OracleDbType.Varchar2, req.FullName, ParameterDirection.Input);
        cmd.Parameters.Add("p_birth_date", OracleDbType.Date, req.BirthDate.Date, ParameterDirection.Input);
        cmd.Parameters.Add("p_phone", OracleDbType.Varchar2, req.Phone, ParameterDirection.Input);
        cmd.Parameters.Add("p_policy_number", OracleDbType.Varchar2, req.PolicyNumber, ParameterDirection.Input);
        var pId = cmd.Parameters.Add("p_patient_id", OracleDbType.Decimal, ParameterDirection.Output);

        await cmd.ExecuteNonQueryAsync();
        return GetOutInt(pId) ?? 0;
    }

    public Task<List<Dictionary<string, object?>>> RegistrarSearchPatientsAsync(string? query) =>
        ExecuteCursorProcAsync("REGISTRAR", "PKG_REGISTRAR.search_patients", cmd =>
        {
            cmd.Parameters.Add("p_search_query", OracleDbType.Varchar2,
                string.IsNullOrWhiteSpace(query) ? DBNull.Value : query, ParameterDirection.Input);
        });

    public async Task BookAppointmentAsync(BookSlotRequest req)
    {
        await using var conn = CreateConnection("REGISTRAR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_REGISTRAR.book_appointment", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, req.AppointmentId, ParameterDirection.Input);
        cmd.Parameters.Add("p_patient_id", OracleDbType.Decimal, req.PatientId, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public Task CancelAppointmentAsync(int appointmentId) =>
        ExecuteRegistrarAppointmentActionAsync("PKG_REGISTRAR.cancel_appointment", appointmentId);

    public Task WithdrawSlotAsync(int appointmentId) =>
        ExecuteRegistrarAppointmentActionAsync("PKG_REGISTRAR.withdraw_slot", appointmentId);

    public Task RestoreSlotAsync(int appointmentId) =>
        ExecuteRegistrarAppointmentActionAsync("PKG_REGISTRAR.restore_slot", appointmentId);

    private async Task ExecuteRegistrarAppointmentActionAsync(string procedure, int appointmentId)
    {
        await using var conn = CreateConnection("REGISTRAR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand(procedure, conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, appointmentId, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public async Task MarkNoShowAsync(int appointmentId, int? doctorId = null)
    {
        await using var conn = CreateConnection(doctorId.HasValue ? "DOCTOR" : "REGISTRAR");
        await conn.OpenAsync();
        var procedure = doctorId.HasValue ? "PKG_DOCTOR.mark_no_show" : "PKG_REGISTRAR.mark_no_show";
        await using var cmd = new OracleCommand(procedure, conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        if (doctorId is int id)
            cmd.Parameters.Add("p_doctor_id", OracleDbType.Decimal, id, ParameterDirection.Input);
        cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, appointmentId, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public Task<List<Dictionary<string, object?>>> GetUnbilledAppointmentsAsync() =>
        ExecuteCursorProcAsync("REGISTRAR", "PKG_REGISTRAR.get_unbilled_appointments");

    public async Task<int> CreateInvoiceAsync(CreateInvoiceRequest req)
    {
        await using var conn = CreateConnection("REGISTRAR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_REGISTRAR.create_invoice", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_appointment_id", OracleDbType.Decimal, req.AppointmentId, ParameterDirection.Input);
        cmd.Parameters.Add("p_discount_percent", OracleDbType.Decimal, req.DiscountPercent, ParameterDirection.Input);
        var pId = cmd.Parameters.Add("p_payment_id", OracleDbType.Decimal, ParameterDirection.Output);

        await cmd.ExecuteNonQueryAsync();
        return GetOutInt(pId) ?? 0;
    }

    public async Task ConfirmPaymentAsync(int paymentId)
    {
        await using var conn = CreateConnection("REGISTRAR");
        await conn.OpenAsync();
        await using var cmd = new OracleCommand("PKG_REGISTRAR.confirm_payment", conn)
        {
            CommandType = CommandType.StoredProcedure,
            BindByName = true
        };
        cmd.Parameters.Add("p_payment_id", OracleDbType.Decimal, paymentId, ParameterDirection.Input);
        await cmd.ExecuteNonQueryAsync();
    }

    public Task<List<Dictionary<string, object?>>> GetInvoicesAsync(int? patientId, string? status) =>
        ExecuteCursorProcAsync("REGISTRAR", "PKG_REGISTRAR.get_invoices", cmd =>
        {
            cmd.Parameters.Add("p_patient_id", OracleDbType.Decimal, (object?)patientId ?? DBNull.Value, ParameterDirection.Input);
            cmd.Parameters.Add("p_status", OracleDbType.Varchar2,
                string.IsNullOrWhiteSpace(status) ? DBNull.Value : status, ParameterDirection.Input);
        });
}
