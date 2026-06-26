FROM node:20-bookworm-slim AS node-runtime

FROM mongo:7.0

ARG GENIEACS_VERSION=1.2.16

COPY --from=node-runtime /usr/local/bin/ /usr/local/bin/
COPY --from=node-runtime /usr/local/lib/node_modules/ /usr/local/lib/node_modules/

RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates openssl tini \
    && node --version \
    && npm --version \
    && npm install -g "genieacs@${GENIEACS_VERSION}" \
    && npm cache clean --force \
    && rm -rf /var/lib/apt/lists/*

RUN mkdir -p /opt/genieacs/ext /var/log/genieacs /certs /data/db

COPY docker-entrypoint.sh /usr/local/bin/acs-entrypoint.sh

RUN chmod +x /usr/local/bin/acs-entrypoint.sh

WORKDIR /opt/genieacs

ENV NODE_OPTIONS=--enable-source-maps \
    GENIEACS_EXT_DIR=/opt/genieacs/ext \
    GENIEACS_MONGODB_CONNECTION_URL=mongodb://127.0.0.1:27017/genieacs

EXPOSE 3000 3443 7547 7548 7557 7558 7567 7568

ENTRYPOINT ["/usr/bin/tini", "--", "acs-entrypoint.sh"]
