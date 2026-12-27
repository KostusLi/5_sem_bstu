-- Повторный запуск сохраняет существующие данные.
IF OBJECT_ID('dbo.FACULTY', 'U') IS NOT NULL RETURN;
SET XACT_ABORT ON;
BEGIN TRANSACTION;

CREATE TABLE dbo.FACULTY (
    FACULTY INT PRIMARY KEY,
    FACULTY_NAME NVARCHAR(100) NOT NULL
);
CREATE TABLE dbo.PULPIT (
    PULPIT INT PRIMARY KEY,
    PULPIT_NAME NVARCHAR(100) NOT NULL,
    FACULTY INT NOT NULL REFERENCES dbo.FACULTY(FACULTY)
);
CREATE TABLE dbo.TEACHER (
    TEACHER INT PRIMARY KEY,
    TEACHER_NAME NVARCHAR(100) NOT NULL,
    PULPIT INT NOT NULL REFERENCES dbo.PULPIT(PULPIT)
);
CREATE TABLE dbo.SUBJECT (
    SUBJECT INT PRIMARY KEY,
    SUBJECT_NAME NVARCHAR(150) NOT NULL,
    PULPIT INT NOT NULL REFERENCES dbo.PULPIT(PULPIT)
);

INSERT dbo.FACULTY VALUES
(1, N'Факультет информационных технологий'), (2, N'Факультет экономики'),
(3, N'Машиностроительный факультет');
INSERT dbo.PULPIT VALUES
(1, N'Программная инженерия', 1), (2, N'Информационные системы', 1),
(3, N'Экономика', 2);
INSERT dbo.TEACHER VALUES
(1, N'Иванов Иван Иванович', 1), (2, N'Петров Пётр Петрович', 2),
(3, N'Сидоров Сидор Сидорович', 3);
INSERT dbo.SUBJECT VALUES
(1, N'Программирование', 1), (2, N'Базы данных', 1), (3, N'Экономика', 3);
COMMIT;
