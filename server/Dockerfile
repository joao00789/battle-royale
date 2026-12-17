FROM node:22-alpine
WORKDIR /app
COPY server.js package.json ./
ENV PORT=7777
EXPOSE 7777/udp
CMD ["node", "server.js"]
