
pipeline {
    agent any

    options {
        timestamps()
        disableConcurrentBuilds()
    }

    environment {
        IMAGE_NAME = 'utanexa-cpp-api'
        IMAGE_TAG = "${BUILD_NUMBER}"
    }

    stages {
        stage('Checkout') {
            steps {
                checkout scm
            }
        }

        stage('Check Tools') {
            steps {
                sh '''
                    git --version
                    cmake --version
                    g++ --version
                    docker --version
                '''
            }
        }

        stage('CMake Configure') {
            steps {
                sh '''
                    cmake -S . -B build \
                      -DCMAKE_BUILD_TYPE=Release
                '''
            }
        }

        stage('C++ Build') {
            steps {
                sh '''
                    cmake --build build --parallel 2
                '''
            }
        }

        stage('Docker Build') {
            steps {
                sh '''
                    docker build \
                      -t ${IMAGE_NAME}:${IMAGE_TAG} \
                      -t ${IMAGE_NAME}:latest .
                '''
            }
        }
    }

    post {
        success {
            echo 'UtaNexa C++ API build successful.'
        }
        failure {
            echo 'Build failed. Check Jenkins console output.'
        }
        always {
            archiveArtifacts artifacts: 'build/utanexa_cpp_api',
                             allowEmptyArchive: true
        }
    }
}
