const { GraphQLError } = require('graphql');
const { sql, getPool } = require('./db');

const resolvers = {
    Query: {
        async getFaculties(_, args) {
            const pool = await getPool();
            const result = await pool.request()
                .input('faculty', sql.Int, args.faculty ?? null)
                .query(`
                    SELECT FACULTY AS faculty, FACULTY_NAME AS faculty_name
                    FROM dbo.FACULTY
                    WHERE @faculty IS NULL OR FACULTY = @faculty
                    ORDER BY FACULTY
                `);

            return result.recordset;
        },

        async getPulpits(_, args) {
            const pool = await getPool();
            const result = await pool.request()
                .input('pulpit', sql.Int, args.pulpit ?? null)
                .query(`
                    SELECT PULPIT AS pulpit, PULPIT_NAME AS pulpit_name, FACULTY AS faculty
                    FROM dbo.PULPIT
                    WHERE @pulpit IS NULL OR PULPIT = @pulpit
                    ORDER BY PULPIT
                `);

            return result.recordset;
        },

        async getTeachers(_, args) {
            const pool = await getPool();
            const result = await pool.request()
                .input('teacher', sql.Int, args.teacher ?? null)
                .query(`
                    SELECT TEACHER AS teacher, TEACHER_NAME AS teacher_name, PULPIT AS pulpit
                    FROM dbo.TEACHER
                    WHERE @teacher IS NULL OR TEACHER = @teacher
                    ORDER BY TEACHER
                `);

            return result.recordset;
        },

        async getSubjects(_, args) {
            const pool = await getPool();
            const result = await pool.request()
                .input('subject', sql.Int, args.subject ?? null)
                .query(`
                    SELECT SUBJECT AS subject, SUBJECT_NAME AS subject_name, PULPIT AS pulpit
                    FROM dbo.SUBJECT
                    WHERE @subject IS NULL OR SUBJECT = @subject
                    ORDER BY SUBJECT
                `);

            return result.recordset;
        },

        async getTeachersByFaculty(_, args) {
            const faculty = args.faculty;
            const pool = await getPool();
            const result = await pool.request().input('faculty', sql.Int, faculty).query(`
                SELECT t.TEACHER AS teacher, t.TEACHER_NAME AS teacher_name, t.PULPIT AS pulpit
                FROM dbo.TEACHER t JOIN dbo.PULPIT p ON p.PULPIT = t.PULPIT
                WHERE p.FACULTY = @faculty
                ORDER BY t.TEACHER
            `);
            return result.recordset;
        },

        async getSubjectsByFaculties(_, args) {
            const faculty = args.faculty;
            const pool = await getPool();
            const result = await pool.request().input('faculty', sql.Int, faculty).query(`
                SELECT p.PULPIT AS pulpit, p.PULPIT_NAME AS pulpit_name,
                       s.SUBJECT AS subject, s.SUBJECT_NAME AS subject_name
                FROM dbo.PULPIT p LEFT JOIN dbo.SUBJECT s ON s.PULPIT = p.PULPIT
                WHERE p.FACULTY = @faculty
                ORDER BY p.PULPIT, s.SUBJECT
            `);

            const groups = new Map();
            for (const { pulpit, pulpit_name, subject, subject_name } of result.recordset) {
                if (!groups.has(pulpit)) {
                    groups.set(pulpit, { pulpit, pulpit_name, faculty, subjects: [] });
                }
                if (subject !== null) groups.get(pulpit).subjects.push({ subject, subject_name, pulpit });
            }
            return [...groups.values()];
        }
    },

    Pulpit: {
        async subjects(parent) {
            if (parent.subjects) return parent.subjects;
            const pool = await getPool();
            const result = await pool.request().input('id', sql.Int, parent.pulpit).query(`
                SELECT SUBJECT AS subject, SUBJECT_NAME AS subject_name, PULPIT AS pulpit
                FROM dbo.SUBJECT WHERE PULPIT = @id ORDER BY SUBJECT
            `);
            return result.recordset;
        }
    },

    Mutation: {
        async setFaculty(_, args) {
            const item = args.faculty;
            if (!item.faculty_name.trim() || item.faculty_name.length > 100) {
                throw new GraphQLError('Поле faculty_name должно содержать от 1 до 100 символов');
            }

            const pool = await getPool();
            try {
                const result = await pool.request()
                    .input('faculty', sql.Int, item.faculty)
                    .input('faculty_name', sql.NVarChar(100), item.faculty_name)
                    .query(`
                        MERGE dbo.FACULTY WITH (HOLDLOCK) AS target
                        USING (SELECT @faculty AS code) AS source
                        ON target.FACULTY = source.code
                        WHEN MATCHED THEN
                            UPDATE SET FACULTY_NAME = @faculty_name
                        WHEN NOT MATCHED THEN
                            INSERT (FACULTY, FACULTY_NAME)
                            VALUES (@faculty, @faculty_name)
                        OUTPUT inserted.FACULTY AS faculty,
                               inserted.FACULTY_NAME AS faculty_name;
                    `);

                return result.recordset[0];
            } catch (error) {
                if (error.number === 547) throw new GraphQLError('Не найден родительский объект');
                throw error;
            }
        },

        async setPulpit(_, args) {
            const item = args.pulpit;
            if (!item.pulpit_name.trim() || item.pulpit_name.length > 100) {
                throw new GraphQLError('Поле pulpit_name должно содержать от 1 до 100 символов');
            }

            const pool = await getPool();
            try {
                const result = await pool.request()
                    .input('pulpit', sql.Int, item.pulpit)
                    .input('pulpit_name', sql.NVarChar(100), item.pulpit_name)
                    .input('faculty', sql.Int, item.faculty)
                    .query(`
                        MERGE dbo.PULPIT WITH (HOLDLOCK) AS target
                        USING (SELECT @pulpit AS code) AS source
                        ON target.PULPIT = source.code
                        WHEN MATCHED THEN
                            UPDATE SET PULPIT_NAME = @pulpit_name, FACULTY = @faculty
                        WHEN NOT MATCHED THEN
                            INSERT (PULPIT, PULPIT_NAME, FACULTY)
                            VALUES (@pulpit, @pulpit_name, @faculty)
                        OUTPUT inserted.PULPIT AS pulpit,
                               inserted.PULPIT_NAME AS pulpit_name,
                               inserted.FACULTY AS faculty;
                    `);

                return result.recordset[0];
            } catch (error) {
                if (error.number === 547) throw new GraphQLError('Не найден родительский объект');
                throw error;
            }
        },

        async setTeacher(_, args) {
            const item = args.teacher;
            if (!item.teacher_name.trim() || item.teacher_name.length > 100) {
                throw new GraphQLError('Поле teacher_name должно содержать от 1 до 100 символов');
            }

            const pool = await getPool();
            try {
                const result = await pool.request()
                    .input('teacher', sql.Int, item.teacher)
                    .input('teacher_name', sql.NVarChar(100), item.teacher_name)
                    .input('pulpit', sql.Int, item.pulpit)
                    .query(`
                        MERGE dbo.TEACHER WITH (HOLDLOCK) AS target
                        USING (SELECT @teacher AS code) AS source
                        ON target.TEACHER = source.code
                        WHEN MATCHED THEN
                            UPDATE SET TEACHER_NAME = @teacher_name, PULPIT = @pulpit
                        WHEN NOT MATCHED THEN
                            INSERT (TEACHER, TEACHER_NAME, PULPIT)
                            VALUES (@teacher, @teacher_name, @pulpit)
                        OUTPUT inserted.TEACHER AS teacher,
                               inserted.TEACHER_NAME AS teacher_name,
                               inserted.PULPIT AS pulpit;
                    `);

                return result.recordset[0];
            } catch (error) {
                if (error.number === 547) throw new GraphQLError('Не найден родительский объект');
                throw error;
            }
        },

        async setSubject(_, args) {
            const item = args.subject;
            if (!item.subject_name.trim() || item.subject_name.length > 150) {
                throw new GraphQLError('Поле subject_name должно содержать от 1 до 150 символов');
            }

            const pool = await getPool();
            try {
                const result = await pool.request()
                    .input('subject', sql.Int, item.subject)
                    .input('subject_name', sql.NVarChar(150), item.subject_name)
                    .input('pulpit', sql.Int, item.pulpit)
                    .query(`
                        MERGE dbo.SUBJECT WITH (HOLDLOCK) AS target
                        USING (SELECT @subject AS code) AS source
                        ON target.SUBJECT = source.code
                        WHEN MATCHED THEN
                            UPDATE SET SUBJECT_NAME = @subject_name, PULPIT = @pulpit
                        WHEN NOT MATCHED THEN
                            INSERT (SUBJECT, SUBJECT_NAME, PULPIT)
                            VALUES (@subject, @subject_name, @pulpit)
                        OUTPUT inserted.SUBJECT AS subject,
                               inserted.SUBJECT_NAME AS subject_name,
                               inserted.PULPIT AS pulpit;
                    `);

                return result.recordset[0];
            } catch (error) {
                if (error.number === 547) throw new GraphQLError('Не найден родительский объект');
                throw error;
            }
        },

        async delFaculty(_, args) {
            const pool = await getPool();
            try {
                const result = await pool.request()
                    .input('faculty', sql.Int, args.faculty)
                    .query('DELETE FROM dbo.FACULTY WHERE FACULTY = @faculty');

                return result.rowsAffected[0] > 0;
            } catch (error) {
                if (error.number === 547) throw new GraphQLError('Сначала удалите связанные записи');
                throw error;
            }
        },

        async delPulpit(_, args) {
            const pool = await getPool();
            try {
                const result = await pool.request()
                    .input('pulpit', sql.Int, args.pulpit)
                    .query('DELETE FROM dbo.PULPIT WHERE PULPIT = @pulpit');

                return result.rowsAffected[0] > 0;
            } catch (error) {
                if (error.number === 547) throw new GraphQLError('Сначала удалите связанные записи');
                throw error;
            }
        },

        async delTeacher(_, args) {
            const pool = await getPool();
            try {
                const result = await pool.request()
                    .input('teacher', sql.Int, args.teacher)
                    .query('DELETE FROM dbo.TEACHER WHERE TEACHER = @teacher');

                return result.rowsAffected[0] > 0;
            } catch (error) {
                if (error.number === 547) throw new GraphQLError('Сначала удалите связанные записи');
                throw error;
            }
        },

        async delSubject(_, args) {
            const pool = await getPool();
            try {
                const result = await pool.request()
                    .input('subject', sql.Int, args.subject)
                    .query('DELETE FROM dbo.SUBJECT WHERE SUBJECT = @subject');

                return result.rowsAffected[0] > 0;
            } catch (error) {
                if (error.number === 547) throw new GraphQLError('Сначала удалите связанные записи');
                throw error;
            }
        }
    }
};

module.exports = resolvers;
