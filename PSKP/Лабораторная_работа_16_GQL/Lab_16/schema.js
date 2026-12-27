const typeDefs = `
    type Faculty {
        faculty: Int!
        faculty_name: String!
    }

    type Pulpit {
        pulpit: Int!
        pulpit_name: String!
        faculty: Int!
        subjects: [Subject!]!
    }

    type Teacher {
        teacher: Int!
        teacher_name: String!
        pulpit: Int!
    }

    type Subject {
        subject: Int!
        subject_name: String!
        pulpit: Int!
    }

    input FacultyInput {
        faculty: Int!
        faculty_name: String!
    }

    input PulpitInput {
        pulpit: Int!
        pulpit_name: String!
        faculty: Int!
    }

    input TeacherInput {
        teacher: Int!
        teacher_name: String!
        pulpit: Int!
    }

    input SubjectInput {
        subject: Int!
        subject_name: String!
        pulpit: Int!
    }

    type Query {
        getFaculties(faculty: Int): [Faculty!]!
        getPulpits(pulpit: Int): [Pulpit!]!
        getTeachers(teacher: Int): [Teacher!]!
        getSubjects(subject: Int): [Subject!]!
        getTeachersByFaculty(faculty: Int!): [Teacher!]!
        getSubjectsByFaculties(faculty: Int!): [Pulpit!]!
    }

    type Mutation {
        setFaculty(faculty: FacultyInput!): Faculty!
        setPulpit(pulpit: PulpitInput!): Pulpit!
        setTeacher(teacher: TeacherInput!): Teacher!
        setSubject(subject: SubjectInput!): Subject!

        delFaculty(faculty: Int!): Boolean!
        delPulpit(pulpit: Int!): Boolean!
        delTeacher(teacher: Int!): Boolean!
        delSubject(subject: Int!): Boolean!
    }
`;

module.exports = typeDefs;
