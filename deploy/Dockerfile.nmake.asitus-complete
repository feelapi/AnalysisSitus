# NOTE: This Dockerfile works with version v2026.1 of Analysis Situs
#  The development branch requires following dependencies

###############################################################################
#
# - OpenCascade:    this is the geometric modeling kernel which provides the
#                   essential services such as B-rep modeling & shape
#                   interrogation, data exchange, shape healing, etc.
#                   https://gitlab.com/ssv/opencascade-analysis-situs.git
#
# - Analysis Situs: the open-source CAD platform providing the feature recognition
#                   services, data model, VTK-based visualization services for
#                   CAD models, and GUI/scripting prototyping framework.
#                   https://gitlab.com/ssv/AnalysisSitus
#
# - Eigen:          linear algebra, vectors, matrices.
#                   https://eigen.tuxfamily.org/index.php?title=Main_Page
#
# - Rapidjson:      output to JSON and export to glTF (Analysis Situs).
#                   https://rapidjson.org
#
# Ex. to build:
# > docker build --pull --rm -f "Dockerfile" -t analysis-situs:latest "." --no-cache
###############################################################################

# ==================================================================
# Global dev environment: 
#   operating system, compiler, building system, dev tools and so on.
# ==================================================================

ARG UBUNTU_VERSION=24.04

FROM ubuntu:${UBUNTU_VERSION} AS build-platform

ENV DEBIAN_FRONTEND=noninteractive

# Route apt through a Russian mirror and retry flaky downloads. The default
# archive.ubuntu.com endpoint is unreliable from this CI host's network.
RUN sed -i 's|http://archive.ubuntu.com/ubuntu|http://mirror.yandex.ru/ubuntu|g; s|http://security.ubuntu.com/ubuntu|http://mirror.yandex.ru/ubuntu|g' /etc/apt/sources.list \
    && echo 'Acquire::Retries "5";' > /etc/apt/apt.conf.d/80-retries

RUN --mount=type=cache,target=/var/cache/apt \
    apt-get update && apt-get install -y --no-install-recommends \
                                         ca-certificates \
                                         curl \
                                         tar \
                                         \
                                         build-essential \
                                         git \
                                         cmake \
                                         ccache \
                                         \
                                         # OpenCascade deps #
                                         tcl-dev \
                                         tk-dev \
                                         libfreetype-dev \
                                         libfreeimage-dev \
                                         zlib1g-dev \
                                         \
                                         # Mobius deps #
                                         libeigen3-dev \
                                         \
                                         # ASitus deps #
                                         rapidjson-dev \
                                         libgl1-mesa-dev \
                                         \
                                         # QT tools #
                                         qt6-base-dev \
                                         qt6-base-dev-tools \
                                         qt6-declarative-dev \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/* /tmp/* /var/tmp/*

# =======================
#  VTK
# =======================

FROM build-platform AS build-vtk

ARG VTK_VERSION

# Download the sources and unpack them
RUN echo "===> Build VTK ${VTK_VERSION}" \
    && mkdir -p /vtk/src \
    && curl -fSL "https://github.com/Kitware/VTK/archive/refs/tags/${VTK_VERSION}.tar.gz" -o /tmp/vtk.tar.gz \
    && tar -xzf /tmp/vtk.tar.gz -C /vtk/src --strip-components=1 \
    && rm /tmp/vtk.tar.gz

# Configure the projects
ARG BUILD_MODE

RUN cmake \
    -G "Unix Makefiles" \
    -S /vtk/src \
    -B /vtk/build \
    -Wno-dev \
    \
    -DCMAKE_BUILD_TYPE=${BUILD_MODE} \
    -DCMAKE_INSTALL_PREFIX=/vtk/install \
    -DCMAKE_C_COMPILER=gcc \
    -DCMAKE_CXX_COMPILER=g++ \
    \
    -DVTK_BUILD_ALL_MODULES=OFF \
    -DBUILD_TESTING=OFF \
    -DBUILD_EXAMPLES=OFF \
    -DBUILD_SHARED_LIBS=ON \
    -DVTK_RENDERING_BACKEND=OpenGL2 \
    -DModule_vtkRenderingCore=ON \
    \
    -DVTK_GROUP_ENABLE_Qt=YES \
    -DVTK_QT_VERSION=6 \
    -DVTK_GROUP_ENABLE_Imaging=YES \
    -DVTK_GROUP_ENABLE_Rendering=YES \
    -DVTK_GROUP_ENABLE_Views=YES \
    \
    -DVTK_MODULE_ENABLE_VTK_InfovisCore=YES \
    -DVTK_MODULE_ENABLE_VTK_InfovisLayout=YES \
    -DVTK_MODULE_ENABLE_VTK_GUISupportQtQuick=NO \
    \
    -DVTK_RENDERING_BACKEND=OpenGL2 \
    -DVTK_WRAP_PYTHON=OFF

# Compile & install the generated projects
RUN cmake --build   /vtk/build -j$(nproc) \
    && cmake --install /vtk/build

# ==============================
#  OpenGeom 
#   in-house fork of OpenCascade
# ==============================
FROM build-platform AS build-opengeom

# Download the sources and unpack them
ARG OPENGEOM_VERSION

RUN echo "===> Build OPENGEOM ${OPENGEOM_VERSION}" \
    && mkdir -p /opengeom/src \
    && curl -fSL "https://gitlab.com/ssv/opencascade-analysis-situs/-/archive/${OPENGEOM_VERSION}/opencascade-analysis-situs-${OPENGEOM_VERSION}.tar.gz" -o /tmp/opengeom.tar.gz \
    && tar -xzf /tmp/opengeom.tar.gz -C /opengeom/src --strip-components=1 \
    && rm /tmp/opengeom.tar.gz

# Configure the projects
ARG BUILD_MODE

RUN cmake \
    -G "Unix Makefiles" \
    -S /opengeom/src \
    -B /opengeom/build \
    -Wno-dev \
    \
    -DCMAKE_BUILD_TYPE=${BUILD_MODE} \
    -DCMAKE_C_COMPILER=gcc \
    -DCMAKE_CXX_COMPILER=g++ \
    -DCMAKE_INSTALL_RPATH="" \
    -DCMAKE_INSTALL_PREFIX=/opengeom/install \
    \
    -DBUILD_MODULE_Draw=on \
    -DBUILD_DOC_Overview=off \
    \
    -DUSE_FREEIMAGE=on \
    -DUSE_FFMPEG=off \
    -DUSE_VTK=off \
    -DUSE_TBB=off

# Compile & install the generated projects
RUN cmake --build   /opengeom/build -j$(nproc) \
    && cmake --install /opengeom/build

# RUN if [ "${BUILD_MODE}" = "Debug" ] ; then \
#         mkdir -p /opengeom/install/usr/libd && \
#         mv /opengeom/install/usr/lib/* /opengeom/install/usr/libd; \
#     fi

# ===================
#  Mobius
# ===================
FROM build-platform AS build-mobius

COPY --from=build-opengeom  /opengeom/install /usr/local

# Download the sources and unpack them
ARG MOBIUS_VERSION

RUN echo "MOBIUS_VERSION == ${MOBIUS_VERSION}" \
    && mkdir -p /mobius/sources \
    && curl -fSL "https://gitlab.com/ssv/Mobius/-/archive/${MOBIUS_VERSION}/Mobius-${MOBIUS_VERSION}.tar.gz" -o /tmp/mobius.tar.gz \
    && tar -xzf /tmp/mobius.tar.gz -C /mobius/sources --strip-components=1 \
    && rm /tmp/mobius.tar.gz

# Configure the projects
ARG BUILD_MODE

RUN cmake \
    -G "Unix Makefiles" \
    -S /mobius/sources \
    -B /mobius/build \
    -Wno-dev \
    \
    -DCMAKE_BUILD_TYPE=${BUILD_MODE} \
    -DCMAKE_C_COMPILER=gcc \
    -DCMAKE_CXX_COMPILER=g++ \
    \
    -DINSTALL_DIR=/mobius/install \
    \
    -DUSE_OPENCASCADE=on \
    -DUSE_ADOLC=off \
    -DUSE_TBB=off \
    \
    -D3RDPARTY_DIR=/usr/local \
    -D3RDPARTY_EIGEN_DIR=/usr/include/eigen3/ \
    -D3RDPARTY_OCCT_INCLUDE_DIR=/usr/local/include/opencascade \
    -D3RDPARTY_OCCT_LIBRARY_DIR=/usr/local/lib \
    -D3RDPARTY_TBB_INCLUDE_DIR=/usr/local/include \
    -D3RDPARTY_TBB_LIBRARY_DIR=/usr/local/lib

# Compile & install the generated projects
RUN cmake --build   /mobius/build -j$(nproc) \
    && cmake --install /mobius/build

# =======================
#  Analysis Situs
# =======================
FROM build-platform AS build-asitus

COPY --from=build-vtk       /vtk/install      /usr/local
COPY --from=build-opengeom  /opengeom/install /usr/local
COPY --from=build-mobius    /mobius/install   /usr/local

# Copy sources from a host machine
COPY asiExe.sh asiExeOffscreen.sh asiExeServer.sh CMakeLists.txt /asitus/
COPY docs/                                                       /asitus/docs
COPY cmake/                                                      /asitus/cmake
COPY scripts/                                                    /asitus/scripts/
COPY data/                                                       /asitus/data/
COPY src/                                                        /asitus/src/

# Configure the projects
ARG BUILD_MODE

RUN cmake \
    -G "Unix Makefiles" \
    -S /asitus \
    -B /asitus/build \
    -Wno-dev \
    \
    -DCMAKE_BUILD_TYPE=${BUILD_MODE} \
    -DCMAKE_C_COMPILER=gcc \
    -DCMAKE_CXX_COMPILER=g++ \
    \
    -DINSTALL_DIR=/asitus/install \
    -DSDK_INSTALL_SUBDIR="" \
    \
    -D3RDPARTY_DIR=/usr/local \
    -DDISTRIBUTION_TYPE=Complete \
    \
    -DUSE_MOBIUS=on \
    -DUSE_INSTANT_MESHES=off \
    -DUSE_RAPIDJSON=on \
    -DUSE_NETGEN=off \
    -DUSE_THREADING=off \
    \
    -D3RDPARTY_OCCT_LIBRARY_DIR=/usr/local/lib \
    -D3RDPARTY_OCCT_INCLUDE_DIR=/usr/local/include/opencascade \
    -D3RDPARTY_mobius_LIBRARY_DIR=/usr/local/lib \
    -D3RDPARTY_mobius_INCLUDE_DIR=/usr/local/include/mobius \
    -D3RDPARTY_EIGEN_DIR=/usr/include/eigen3/ \
    -D3RDPARTY_tcl_INCLUDE_DIR=/usr/include/tcl8.6 \
    -D3RDPARTY_tcl_LIBRARY_DIR=/usr/lib/x86_64-linux-gnu \
    -D3RDPARTY_freetype_INCLUDE_DIR=/usr/include/freetype2 \
    -D3RDPARTY_freetype_LIBRARY_DIR=/usr/lib/x86_64-linux-gnu \
    -D3RDPARTY_freeimage_INCLUDE_DIR=/usr/include \
    -D3RDPARTY_freeimage_LIBRARY_DIR=/usr/lib

# Compile & install the generated projects
RUN cmake --build   /asitus/build -j$(nproc) \
    && cmake --install /asitus/build

# ======================================================================                                         
# Target : Platform + Deps (Qt, VTK, OCCT, TBB, Eigen)
# ======================================================================
FROM ubuntu:${UBUNTU_VERSION} AS final
ENV DEBIAN_FRONTEND=noninteractive

RUN sed -i 's|http://archive.ubuntu.com/ubuntu|http://mirror.yandex.ru/ubuntu|g; s|http://security.ubuntu.com/ubuntu|http://mirror.yandex.ru/ubuntu|g' /etc/apt/sources.list \
    && apt-get update && apt-get install -y --no-install-recommends \
                                         \
                                         # Rendering tools #
                                         libxt6 \
                                         libgl1 \
                                         \
                                         # QT libraries #
                                         libqt6core6t64 \
                                         libqt6gui6 \
                                         libqt6widgets6 \
                                         libqt6svg6 \
                                         qt6-svg-dev \
                                         libqt6network6 \
                                         libqt6openglwidgets6 \
                                         libqt6opengl6 \
                                         qt6-image-formats-plugins \
                                         qt6-qpa-plugins \
                                         \
                                         libfreeimage3 \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/*

COPY --from=build-asitus /asitus/install/bin/     /usr/local/asitus
COPY asiExe.sh asiExeOffscreen.sh asiExeServer.sh /usr/local/asitus/

WORKDIR /usr/local/asitus

# ### Run with: docker run --rm -it -e DISPLAY=192.168.1.102:0.0 asitus-complete:latest

# ### Headless run:
# ### ./asiExeOffscreen.sh "/runcommand='make-box a 0 0 0 1 1 1; set-as-part a; save-step s.stp'"

