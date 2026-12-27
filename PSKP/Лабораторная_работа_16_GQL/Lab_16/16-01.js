const http = require('http');
const { createYoga, createSchema } = require('graphql-yoga');
const typeDefs = require('./schema');
const resolvers = require('./resolvers');

const schema = createSchema({ typeDefs, resolvers });
const yoga = createYoga({ schema });

const server = http.createServer(yoga);

server.listen(3000, 'localhost', () => {
    console.log('http://localhost:3000/graphql');
});